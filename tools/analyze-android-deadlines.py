"""Attribute observed Android frame deadlines and CPU thread states.

Uses Perfetto BOOTTIME, SurfaceFlinger MONOTONIC clock snapshots and optional
simpleperf samples exported as JSONL. Scheduling times are exact trace overlap;
sampled function costs remain estimates. In-flight frames at trace edges and
ambiguous presentation associations are explicitly retained as such.
"""
import argparse
import bisect
from collections import Counter
import csv
import json
from pathlib import Path
import re

import numpy as np
from perfetto.trace_processor import TraceProcessor


def overlap(start, end, spans):
    # Callers supply disjoint spans sorted by start (one thread/state or one
    # nonrecursive marker). Long sched traces contain millions of intervals;
    # inspect only the spans that can intersect this window.
    index = max(0, bisect.bisect_right(spans, (start, float('inf'))) - 1)
    total = 0
    while index < len(spans) and spans[index][0] < end:
        a, b = spans[index]
        total += max(0, min(end, b) - max(start, a))
        index += 1
    return total / 1e6


def correlate_buffers(query, marks, presented, frames, issues, swaps, shift, period, start, end, state_times):
    """Join BLAST buffer numbers, and validate temporal joins rather than hiding them."""
    acquisitions=query("SELECT name,ts,dur FROM slice WHERE name GLOB 'acquireNextBufferLocked *org.ssf2t*frame=*' AND dur>=0 ORDER BY ts")
    latches=query("SELECT name,ts FROM slice WHERE name GLOB 'latchBuffer *org.ssf2t*' ORDER BY ts")
    if not acquisitions or not latches:
        return {'available':False,'reason':'No per-buffer gfx markers in this capture'}
    for row in acquisitions:
        row['buffer_id']=int(re.search(r'frame=(\d+)',row['name'])[1])
    for row in latches:
        row['buffer_id']=int(row['name'].rsplit(' - ',1)[1])
    presents=[m for m in marks if m['name']=='ReXGlue::vkQueuePresent']
    pt=[x['ts'] for x in presents];lt=[x['ts'] for x in latches]
    # Anchor the BufferQueue's monotonically increasing frame number on acquire
    # callbacks actually contained in the CPU vkQueuePresent call. Validate the
    # same fixed offset over the rest, including numbers skipped by the consumer.
    anchors=Counter()
    for row in acquisitions:
        i=bisect.bisect_right(pt,row['ts'])-1
        if i>=0 and row['ts']<=presents[i]['ts']+presents[i]['dur']:
            anchors[row['buffer_id']-i]+=1
    if not anchors:
        return {'available':False,'reason':'No contained CPU-present/acquire anchor'}
    offset,anchor_count=anchors.most_common(1)[0]
    by_buffer={x['buffer_id']:x for x in acquisitions}
    associated=[];phase=[];seen_latches=Counter()
    for row in presented:
        actual=row['actual_present_ns'];i=bisect.bisect_right(lt,actual)-1
        if i>=0 and 0<actual-lt[i]<period:
            associated.append((row,latches[i]));phase.append(actual-lt[i]);seen_latches[i]+=1
    phase_ns=int(np.median(phase))
    phase_guard_ns=int(max(abs(value-phase_ns) for value in phase))+100_000
    anchor_validations=[]
    for row in acquisitions:
        i=row['buffer_id']-offset
        if 0<=i<len(presents):
            lag=row['ts']-presents[i]['ts']
            anchor_validations.append(-100_000<=lag<period)
    ft=[x['ts'] for x in frames];it=[x['ts'] for x in issues]
    paint_acquires=[m for m in marks if m['name']=='ReXGlue::AcquireSwapchainImage']
    at=[x['ts'] for x in paint_acquires]
    updates=[m for m in marks if m['name']=='SSF2T::FightStep'];ut=[x['ts'] for x in updates]
    guest_submits=[m for m in marks if m['name']=='ReXGlue::vkQueueSubmitGuest']
    rows=[]
    for (previous,old_latch),(current,latch) in zip(associated,associated[1:]):
        actual=current['actual_present_ns'];previous_actual=previous['actual_present_ns']
        if not start<=previous_actual<actual<=end or actual-previous_actual<1.5*period:
            continue
        buffer_id=latch['buffer_id'];idx=buffer_id-offset
        present=presents[idx] if 0<=idx<len(presents) else None
        acquire=by_buffer.get(buffer_id)
        paint_index=bisect.bisect_right(at,present['ts'])-1 if present else -1
        paint=paint_acquires[paint_index] if paint_index>=0 else None
        frame_index=bisect.bisect_right(ft,paint['ts'])-1 if paint else -1
        frame=frames[frame_index] if frame_index>=0 else None
        issue_index=bisect.bisect_right(it,frame['ts'])-1 if frame else -1
        issue=issues[issue_index] if issue_index>=0 else None
        swap_index=issue_index+shift if shift is not None else -1
        swap=swaps[swap_index] if 0<=swap_index<len(swaps) else None
        update_index=bisect.bisect_right(ut,swap['ts'])-1 if swap else -1
        update=updates[update_index] if update_index>=0 else None
        deadline=previous_actual+int(period)-phase_ns
        # Bound phase uncertainty by the full observed spread plus 0.1 ms.
        # Do not turn a median estimated deadline into an exact hidden cutoff.
        guard=phase_guard_ns
        marker_context=[m['name'] for m in marks if frame and m['tid']==frame['tid'] and m['ts']<=deadline<m['ts']+m['dur']]
        anchor_valid=bool(present and acquire and -100_000<=acquire['ts']-present['ts']<period)
        def first_stage_at(cutoff):
            if not (anchor_valid and frame and swap):
                return 'unresolved_trace_boundary_or_buffer_join'
            if swap['ts']>cutoff:
                return 'guest_frame_production_before_VdSwap'
            if frame['ts']>cutoff:
                context=[m['name'] for m in marks if m['tid']==frame['tid'] and m['ts']<=cutoff<m['ts']+m['dur']]
                return ('Vulkan_submit' if 'ReXGlue::vkQueueSubmitGuest' in context else
                        'Vulkan_pre_submit_EndSubmission' if 'ReXGlue::EndSubmission' in context else
                        'render_command_preparation_or_guest_ring_wait')
            if paint['ts']>cutoff:
                return 'UI_paint_scheduling_after_render'
            if present['ts']+present['dur']>cutoff:
                return 'presentation_preparation_or_queue_present'
            if current['frame_ready_ns'] and current['frame_ready_ns']>cutoff:
                return 'submitted_buffer_readiness_after_latch_deadline'
            if acquire['ts']>cutoff:
                return 'BufferQueue_BLAST_delivery_after_latch_deadline'
            return 'SF_transaction_latch_scheduling_or_hidden_cutoff'
        possible=sorted({first_stage_at(point) for point in (deadline-guard,deadline,deadline+guard)})
        stage=possible[0] if len(possible)==1 else 'ambiguous_within_observed_latch_phase_spread'
        relevant_submits=[m for m in guest_submits if frame and (frames[frame_index-1]['ts'] if frame_index else start)<=m['ts']<=frame['ts']]
        rows.append({'buffer_id':buffer_id,'previous_buffer_id':old_latch['buffer_id'],
                     'cpu_present_buffer_anchor_valid':anchor_valid,
                     'skipped_buffer_numbers':max(0,buffer_id-old_latch['buffer_id']-1),
                     'frame_id':int(frame['name'].rsplit('/',1)[1]) if frame else None,
                     'estimated_first_missed_latch_boottime_ns':deadline,'deadline_guard_ms':guard/1e6,
                     'possible_first_stages':' | '.join(possible),
                     'first_observed_stage':'inconclusive_no_visible_latch_deadline',
                     'latch_deadline_visible':False,'verified_latch_deadline_ns':None,
                     'inferred_first_stage':stage,'FightStep_ns':update['ts'] if update else None,
                     'VdSwap_ns':swap['ts'] if swap else None,'IssueSwap_ns':issue['ts'] if issue else None,
                     'last_guest_submit_end_ns':max((m['ts']+m['dur'] for m in relevant_submits),default=None),
                     'render_closed_ns':frame['ts'] if frame else None,
                     'paint_acquire_start_ns':paint['ts'] if paint else None,
                     'vkQueuePresent_start_ns':present['ts'] if present else None,
                     'vkQueuePresent_end_ns':present['ts']+present['dur'] if present else None,
                     'BLAST_acquire_ns':acquire['ts'] if acquire else None,
                     'SF_ready_ns':current['frame_ready_ns'],'SF_latch_ns':latch['ts'],
                     'SF_actual_present_ns':actual,'presentation_interval_ms':(actual-previous_actual)/1e6,
                     'render_frame_changed_during_paint':bool(frame and present and frame_index+1<len(frames) and frames[frame_index+1]['ts']<present['ts']),
                     'active_render_markers_at_missed_latch':marker_context})
        row=rows[-1]
        stages=[]
        if update:
            stages.append(('update',update['tid'],update['ts'],update['ts']+update['dur']))
        if update and swap:
            stages.append(('guest_update_to_swap',swap['tid'],update['ts'],swap['ts']+swap['dur']))
        if frame and frame_index>0:
            stages.append(('render_interval',frame['tid'],frames[frame_index-1]['ts'],frame['ts']))
        if paint and present:
            stages.append(('UI_paint_preparation',present['tid'],paint['ts'],present['ts']))
        if present:
            stages.append(('vkQueuePresent',present['tid'],present['ts'],present['ts']+present['dur']))
        for label,tid,left,right in stages:
            for key,value in state_times(tid,left,right).items():
                row[label+'_'+key]=value
        for key in ('running_ms','runnable_ms','blocked_ms','unobserved_ms'):
            row['guest_submit_'+key]=sum(state_times(m['tid'],m['ts'],m['ts']+m['dur'])[key] for m in relevant_submits)
    return {'available':True,'cpu_present_buffer_id_offset':offset,'contained_anchor_count':anchor_count,
            'competing_anchor_offsets':dict(anchors),'acquire_anchor_checks':len(anchor_validations),
            'acquire_checks_within_one_period':sum(anchor_validations),
            'actual_to_latch_matched_pairs':len(associated),'distinct_latches':len(seen_latches),
            'duplicate_latch_associations':sum(v-1 for v in seen_latches.values()),
            'actual_minus_latch_median_ms':phase_ns/1e6,
            'actual_minus_latch_p05_p95_ms':(np.percentile(phase,[5,95])/1e6).tolist(),
            'join_note':'Buffer numbers join BLAST acquire and SF latch directly; CPU-present offset is anchored and validated. Render id is latest completed output at paint acquire; in-paint changes are flagged. The missed latch grid is inferred, not an exported per-buffer deadline.',
            'late_buffers':rows,'first_stages':dict(Counter(x['first_observed_stage'] for x in rows)),
            'inferred_first_stages':dict(Counter(x['inferred_first_stage'] for x in rows))}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--samples', type=Path)
    parser.add_argument('--output-directory', type=Path,
                        help='Write derived results separately, preserving reference analyses')
    parser.add_argument('--start-offset', type=float, default=2,
                        help='Seconds after trace start (default: 2)')
    parser.add_argument('--seconds', type=float,
                        help='Use an exact common window instead of trimming the end')
    args = parser.parse_args()
    directory = args.directory
    output_directory = args.output_directory or directory
    output_directory.mkdir(parents=True, exist_ok=True)
    samples = []
    if args.samples:
        samples = [json.loads(line) for line in args.samples.read_text().splitlines()]
    with TraceProcessor(trace=str(directory / 'gameplay.perfetto-trace')) as trace:
        def query(sql):
            return [vars(row) for row in trace.query(sql)]

        bounds, = query('SELECT start_ts, end_ts FROM trace_bounds')
        start = bounds['start_ts'] + round(args.start_offset*1e9)
        end = start+round(args.seconds*1e9) if args.seconds is not None else bounds['end_ts']-2_000_000_000
        if not bounds['start_ts']<=start<end<=bounds['end_ts']:
            raise ValueError('Requested analysis window is outside the trace')
        clocks = query("SELECT clock_value, ts-clock_value AS offset FROM clock_snapshot WHERE clock_name='MONOTONIC' ORDER BY clock_value")
        clock_times = [row['clock_value'] for row in clocks]

        def to_boot(stamp):
            return stamp + clocks[max(0, bisect.bisect_right(clock_times, stamp)-1)]['offset']

        marks = query("""SELECT s.id, s.name, s.ts, s.dur, s.parent_id, thread.tid, thread.name AS thread_name
            FROM slice s JOIN thread_track tt ON tt.id=s.track_id JOIN thread USING(utid)
            WHERE s.dur>=0 AND (s.name GLOB 'SSF2T::*' OR s.name GLOB 'ReXGlue::*') ORDER BY s.ts""")
        series = {}
        for name in ('SSF2T::FightStep', 'SSF2T::VdSwap', 'ReXGlue::IssueSwap',
                     'ReXGlue::SubmitGuestCommands', 'ReXGlue::vkQueueSubmitGuest',
                     'ReXGlue::SubmitPresentation', 'ReXGlue::vkQueuePresent'):
            series[name] = [row for row in marks if row['name'] == name]
        frames = [row for row in marks if row['name'].startswith('ReXGlue::GpuFrame/')]
        render_tid = frames[0]['tid']
        states = query(f"""SELECT thread.tid, thread.name, st.ts, st.dur, st.state
            FROM thread_state st JOIN thread USING(utid) JOIN process USING(upid)
            WHERE process.pid={int((directory/'app-pid.txt').read_text())} AND st.dur>0 ORDER BY st.ts""")
        by_state = {}
        for row in states:
            state = 'running' if row['state']=='Running' else 'runnable' if row['state'].startswith('R') else 'blocked'
            by_state.setdefault(row['tid'], {}).setdefault(state, []).append((row['ts'], row['ts']+row['dur']))

        def state_times(tid, left, right):
            result = {state+'_ms': overlap(left, right, by_state.get(tid, {}).get(state, []))
                      for state in ('running', 'runnable', 'blocked')}
            result['unobserved_ms'] = max(0, (right-left)/1e6-sum(result.values()))
            return result

        presented = []
        with (directory/'presentation.csv').open(newline='') as source:
            for row in csv.DictReader(source):
                presented.append({key: to_boot(int(value)) if 0<int(value)<2**63-1 else None
                                  for key,value in row.items()})
        intervals = np.diff([row['actual_present_ns'] for row in presented])
        # Infer the refresh grid from the regular, shortest presentation intervals.
        # The display's advertised 16.666666 ms is not substituted for measured cadence.
        period = float(np.median(intervals[(intervals>5_000_000)&(intervals<20_000_000)]))
        swaps = series['SSF2T::VdSwap']; issues = series['ReXGlue::IssueSwap']
        # Each VdSwap writes one XE_SWAP token to the FIFO ring (xboxkrnl_video.cpp).
        # Use one constant order offset, rejecting any noncausal alignment.
        candidates = []
        for shift in range(-4, 5):
            lags = [issue['ts']-swaps[index+shift]['ts'] for index,issue in enumerate(issues)
                    if 0<=index+shift<len(swaps)]
            if lags and min(lags)>=0:
                candidates.append((float(np.median(lags)),shift))
        shift = min(candidates)[1] if candidates else None
        issue_times = [row['ts'] for row in issues]
        fight_times = [row['ts'] for row in series['SSF2T::FightStep']]
        present_times = [row['ts'] for row in series['ReXGlue::vkQueuePresent']]
        frame_times = [row['ts'] for row in frames]

        def prior(rows, times, stamp):
            index = bisect.bisect_right(times, stamp)-1
            return rows[index] if index>=0 else None

        def sampled_costs(left, right, tid):
            inclusive = Counter(); leaf = Counter(); buckets = Counter()
            for sample in samples:
                if sample['tid']!=tid or not left<=sample['ts']<right:
                    continue
                leaf[sample['symbol']]+=sample['period']
                for name in set(sample['stack']):
                    inclusive[name]+=sample['period']
                stack='\n'.join(sample['stack'])
                bucket = ('vkCmdBeginRendering' if 'vkCmdBeginRendering' in stack else
                          'vkResetCommandPool' if 'vkResetCommandPool' in stack else
                          'deferred_command_recording' if 'DeferredCommandBuffer::Execute' in stack else
                          'other_EndSubmission' if 'VulkanCommandProcessor::EndSubmission' in stack else
                          'draw_preparation' if 'VulkanCommandProcessor::IssueDraw' in stack else
                          'guest_register_wait' if 'WAIT_REG_MEM' in stack else 'other')
                buckets[bucket]+=sample['period']
            return {'buckets_estimated_ms':{k:v/1e6 for k,v in buckets.items()},
                    'inclusive_estimated_ms':[(n,v/1e6) for n,v in inclusive.most_common(24)],
                    'self_estimated_ms':[(n,v/1e6) for n,v in leaf.most_common(12)]}

        late_render = []
        for previous,current in zip(frames,frames[1:]):
            left,right=previous['ts'],current['ts']
            if not start<=left<right<=end or right-left<1.5*period:
                continue
            deadline=left+int(period)
            issue_index=bisect.bisect_right(issue_times,right)-1
            issue=issues[issue_index] if issue_index>=0 else None
            swap_index=issue_index+shift if shift is not None else -1
            swap=swaps[swap_index] if 0<=swap_index<len(swaps) else None
            fight=prior(series['SSF2T::FightStep'],fight_times,swap['ts']) if swap else None
            submits=[row for row in series['ReXGlue::vkQueueSubmitGuest'] if left<=row['ts']<right]
            at_deadline=[row for row in marks if row['tid']==render_tid and row['ts']<=deadline<row['ts']+row['dur']]
            first=('guest_frame_production_before_VdSwap' if swap and swap['ts']>deadline else
                   'Vulkan_command_preparation_EndSubmission' if any(row['name']=='ReXGlue::EndSubmission' for row in at_deadline) and not any(row['name']=='ReXGlue::vkQueueSubmitGuest' for row in at_deadline) else
                   'Vulkan_submit' if any(row['name']=='ReXGlue::vkQueueSubmitGuest' for row in at_deadline) else
                   'render_command_processing_or_guest_ring_wait')
            row={'frame_id':int(current['name'].rsplit('/',1)[1]),'start_boottime_ns':left,
                 'end_boottime_ns':right,'relative_render_deadline_ns':deadline,'wall_ms':(right-left)/1e6,
                 **state_times(render_tid,left,right),'first_observed_stage':first,
                 'VdSwap_ns':swap['ts'] if swap else None,'FightStep_ns':fight['ts'] if fight else None,
                 'IssueSwap_ns':issue['ts'] if issue else None,
                 'last_guest_submit_end_ns':max((x['ts']+x['dur'] for x in submits),default=None),
                 'active_markers_at_deadline':[x['name'] for x in at_deadline],
                 'sampled_costs':sampled_costs(left,right,render_tid)}
            submit_spans=[(m['ts'],m['ts']+m['dur']) for m in submits]
            submit_states={key:sum(state_times(render_tid,max(left,a),min(right,b))[key]
                                  for a,b in submit_spans if min(right,b)>max(left,a))
                           for key in ('running_ms','runnable_ms','blocked_ms','unobserved_ms')}
            for key,value in submit_states.items():
                row['guest_submit_'+key]=value
                row['command_preparation_and_wait_'+key]=max(0,row[key]-value)
            # Separate nested submit/present from preparation rather than double-counting.
            for label,names in [('end_submission',{'ReXGlue::EndSubmission'}),
                                ('guest_submit',{'ReXGlue::vkQueueSubmitGuest'}),
                                ('present',{'ReXGlue::vkQueuePresent'})]:
                spans=[(x['ts'],x['ts']+x['dur']) for x in marks if x['tid']==render_tid and x['name'] in names]
                row[label+'_wall_ms']=overlap(left,right,spans)
            row['pre_submit_EndSubmission_wall_ms']=max(0,row['end_submission_wall_ms']-row['guest_submit_wall_ms'])
            row['end_submission_calls']=[]
            for call in (m for m in marks if m['tid']==render_tid and m['name']=='ReXGlue::EndSubmission'
                         and m['ts']<right and m['ts']+m['dur']>left):
                a=max(left,call['ts']);b=min(right,call['ts']+call['dur'])
                child_submits=[m for m in series['ReXGlue::vkQueueSubmitGuest']
                               if call['ts']<=m['ts']<call['ts']+call['dur']]
                first_submit=min((m['ts'] for m in child_submits),default=None)
                row['end_submission_calls'].append({
                    'entry_ns':call['ts'],'exit_ns':call['ts']+call['dur'],
                    'interval_overlap_start_ns':a,'interval_overlap_end_ns':b,
                    'interval_overlap_wall_ms':(b-a)/1e6,
                    'entry_from_interval_start_ms':(call['ts']-left)/1e6,
                    'pre_entry_states':state_times(render_tid,left,call['ts'])
                        if call['ts']>left else None,
                    'first_submit_ns':first_submit,
                    'crosses_relative_deadline_before_submit':call['ts']<=deadline<call['ts']+call['dur']
                        and (first_submit is None or deadline<first_submit),
                    **state_times(render_tid,a,b),
                    'pre_submit_states':state_times(render_tid,a,min(b,first_submit))
                        if first_submit is not None and first_submit>a else None})
            for key in ('running_ms','runnable_ms','blocked_ms','unobserved_ms'):
                row['end_submission_'+key]=sum(c[key] for c in row['end_submission_calls'])
                row['outside_end_submission_'+key]=max(0,row[key]-row['end_submission_'+key])
            late_render.append(row)

        # All observable missed display slots receive a row. The latency API has
        # no buffer/frame id shared with GpuFrame: report correlation uncertainty.
        late_present=[]
        for previous,current in zip(presented,presented[1:]):
            before=previous['actual_present_ns'];actual=current['actual_present_ns']
            if not start<=before<actual<=end or actual-before<1.5*period:
                continue
            deadline=before+int(period);ready=current['frame_ready_ns'];desired=current['desired_present_ns']
            # Most recent queued CPU present before readiness is an association,
            # not a frame-id join. Record its distance for manual trace inspection.
            cpu_present=prior(series['ReXGlue::vkQueuePresent'],present_times,ready or actual)
            frame=prior(frames,frame_times,cpu_present['ts']) if cpu_present else None
            if ready is None:
                first='unknown_ready_timestamp'
            elif ready>deadline:
                first='producer_buffer_not_ready_by_refresh'
            elif ready<=deadline-2_000_000 and desired and desired<=deadline:
                first='buffer_ready_before_refresh_latch_deadline_unknown'
            else:
                first='latch_margin_or_desired_timestamp_ambiguous'
            late_present.append({'actual_present_boottime_ns':actual,'missed_refresh_boottime_ns':deadline,
                                 'interval_ms':(actual-before)/1e6,'missed_slots':max(0,round((actual-before)/period)-1),
                                 'ready_boottime_ns':ready,'desired_boottime_ns':desired,
                                 'refresh_readiness_observation':first,
                                 'first_observed_stage':'inconclusive_no_visible_latch_deadline',
                                 'latch_deadline_visible':False,'verified_latch_deadline_ns':None,
                                 'candidate_cpu_present_ns':cpu_present['ts'] if cpu_present else None,
                                 'candidate_frame_id':int(frame['name'].rsplit('/',1)[1]) if frame else None,
                                 'frame_join_confidence':'temporal_only_not_shared_buffer_id'})
        thread_summary=[]
        for tid,spans in by_state.items():
            names={row['name'] for row in states if row['tid']==tid}
            thread_summary.append({'tid':tid,'names':sorted(n for n in names if n),**state_times(tid,start,end)})
        selected={name:np.array([x['ts'] for x in rows if start<=x['ts']<end],dtype=np.int64)
                  for name,rows in [('simulation',series['SSF2T::FightStep']),('guest_swap',swaps),('render',frames)]}
        selected['presentation']=np.array([row['actual_present_ns'] for row in presented if start<=row['actual_present_ns']<end],dtype=np.int64)
        rates={}
        for name,stamps in selected.items():
            v=np.diff(stamps)/1e6
            rates[name]={'events':len(stamps),'rate_per_s':len(stamps)/((end-start)/1e9),
                         'p95_ms':float(np.percentile(v,95)),'p99_ms':float(np.percentile(v,99))}
        result={'window_start_ns':start,'window_end_ns':end,'window_seconds':(end-start)/1e9,
                'observed_regular_presentation_period_ms':period/1e6,'observed_cadence_hz':1e9/period,
                'swap_issue_fifo_offset':shift,'rates':rates,'threads':thread_summary,
                'late_render':late_render,'late_presentation':late_present,
                'scheduler_states_available':bool(states),
                'limitations':['Render deadline is previous render completion plus observed display period, a cadence deadline rather than a traced per-buffer display deadline.',
                               'FightStep is a call marker; no shared guest-frame id with VdSwap.',
                               'SurfaceFlinger --latency provides no frame id; CPU-present association is temporal. Unknown/ambiguous stages are not assigned a fabricated cause.'],
                'trace_errors':query("SELECT name,value FROM stats WHERE severity IN ('error','data_loss') AND value>0")}
        result['buffer_correlation']=correlate_buffers(query,marks,presented,frames,issues,swaps,shift,period,start,end,state_times)
        (output_directory/'deadlines.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
        buffer_rows=result['buffer_correlation'].get('late_buffers',[])
        if buffer_rows:
            with (output_directory/'late-buffer-stages.csv').open('w',newline='') as output:
                keys=[k for k in buffer_rows[0] if k!='active_render_markers_at_missed_latch']
                writer=csv.DictWriter(output,fieldnames=keys,extrasaction='ignore');writer.writeheader();writer.writerows(buffer_rows)
        for filename,rows in [('late-render.csv',late_render),('late-presentation.csv',late_present)]:
            if rows:
                keys=[key for key in rows[0] if key not in ('sampled_costs','active_markers_at_deadline','end_submission_calls')]
                with (output_directory/filename).open('w',newline='') as output:
                    writer=csv.DictWriter(output,fieldnames=keys,extrasaction='ignore');writer.writeheader();writer.writerows(rows)
        print(json.dumps({'rates':rates,'late_render':len(late_render),'late_present':len(late_present),
                          'first_render_stages':dict(Counter(x['first_observed_stage'] for x in late_render)),
                          'first_present_stages':dict(Counter(x['first_observed_stage'] for x in late_present)),
                          'buffer_first_stages':result['buffer_correlation'].get('first_stages'),
                          'trace_errors':result['trace_errors']},indent=2))


if __name__=='__main__':
    main()
