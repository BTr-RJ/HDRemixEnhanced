"""Read CPU ring scopes, guest tick evidence and image identities from Perfetto.

Cadence deadlines are relative game-production budgets, never latch deadlines.
The SurfaceFlinger latency API lacks buffer IDs; the final latch/present join
remains temporal and its coverage and ambiguity are reported explicitly.
"""
import argparse
import bisect
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import re
import numpy as np
from perfetto.trace_processor import TraceProcessor

NS=1_000_000_000
BUDGET=NS/60

def rate(stamps,start,end,events=None):
    values=[s for s in stamps if start<=s<end]
    delta=np.diff(values)/1e6
    return {'events':len(values) if events is None else events,
        'rate_per_s':(len(values) if events is None else events)/((end-start)/NS),
        'p95_ms':float(np.percentile(delta,95)) if len(delta) else None,
        'p99_ms':float(np.percentile(delta,99)) if len(delta) else None}

def intersect(left,right,spans):
    i=max(0,bisect.bisect_right(spans,(left,float('inf')))-1);total=0
    while i<len(spans) and spans[i][0]<right:
        a,b=spans[i];total+=max(0,min(right,b)-max(left,a));i+=1
    return total/1e6

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory',type=Path)
    parser.add_argument('--start-offset',type=float,default=2)
    parser.add_argument('--seconds',type=float)
    args=parser.parse_args();d=args.directory
    with TraceProcessor(trace=str(d/'gameplay.perfetto-trace')) as tp:
        def query(sql):return [vars(r) for r in tp.query(sql)]
        bounds,=query('SELECT start_ts,end_ts FROM trace_bounds')
        errors=query("SELECT name,value FROM stats WHERE severity IN ('error','data_loss') AND value>0")
        start=bounds['start_ts']+round(args.start_offset*NS)
        end=start+round(args.seconds*NS) if args.seconds is not None else bounds['end_ts']-2*NS
        assert bounds['start_ts']<=start<end<=bounds['end_ts']
        clocks=query("SELECT clock_value,ts-clock_value AS offset FROM clock_snapshot WHERE clock_name='MONOTONIC' ORDER BY clock_value")
        ct=[c['clock_value'] for c in clocks]
        def boot(t):return int(t)+clocks[max(0,bisect.bisect_right(ct,int(t))-1)]['offset']
        marks=query("""SELECT s.id,s.name,s.ts,s.dur,s.depth,t.tid FROM slice s
            JOIN thread_track tt ON tt.id=s.track_id JOIN thread t ON t.utid=tt.utid
            WHERE s.dur>=0 AND (s.name GLOB 'SSF2T::*' OR s.name GLOB 'ReXGlue::*') ORDER BY s.ts""")
        step=[]
        for m in marks:
            if m['name'].startswith('SSF2T::StepResult/'):
                a=list(map(int,m['name'].split('/')[1:]));step.append({'ts':m['ts'],
                    'frame_before':a[0],'frame_after':a[1],'pace_delta':a[2],
                    'tick_delta':a[3],'work':a[4],'same_work':bool(a[5])})
        sampled=[s for s in step if start<=s['ts']<end]
        valid=[s for s in sampled if s['same_work'] and 0<=s['pace_delta']<256 and s['tick_delta']<=s['pace_delta']]
        advances=sum(s['tick_delta'] for s in valid)
        ids=[];seen_ids=set()
        for s in sampled:
            if s['frame_before'] not in seen_ids:ids.append(s['ts']);seen_ids.add(s['frame_before'])
        id_deltas=Counter((b['frame_before']-a['frame_before'])%(2**32) for a,b in zip(sampled,sampled[1:]))
        simulation={'calls':rate([m['ts'] for m in marks if m['name']=='SSF2T::FightStep'],start,end),
            'logical_guest_frame_advances':rate(ids,start,end),
            'logical_frame_delta_histogram':dict(id_deltas),
            'auxiliary_phase_net_advances':rate([s['ts'] for s in valid if s['tick_delta']],start,end,advances),
            'step_results':len(sampled),'valid_results':len(valid),'unknown_results':len(sampled)-len(valid),
            'calls_without_auxiliary_phase_advance':sum(s['tick_delta']==0 for s in valid),
            'auxiliary_counter_caveat':'work+28 is decremented by 8223BB90 during hitstop; delta zero is not a no-op simulation call.',
            'unique_guest_frame_ids':len({s['frame_before'] for s in sampled}),
            'duplicate_guest_frame_ids':len(sampled)-len({s['frame_before'] for s in sampled}),
            'pace_delta_histogram':dict(Counter(s['pace_delta'] for s in sampled)),
            'tick_delta_histogram':dict(Counter(s['tick_delta'] for s in sampled))}
        with (d/'simulation-step-results.csv').open('w',newline='') as f:
            if sampled:
                w=csv.DictWriter(f,fieldnames=list(sampled[0]));w.writeheader();w.writerows(sampled)

        nominal=int(json.loads((d/'capture-metadata.json').read_text())['initial_period_ns'])
        raw=list(csv.DictReader((d/'presentation.csv').open()))
        presents=[{'actual':boot(r['actual_present_ns']),
                   'ready':boot(r['frame_ready_ns']) if 0<int(r['frame_ready_ns'])<2**63-1 else None} for r in raw]
        actual=[r['actual'] for r in presents]
        in_actual=[x for x in actual if start<=x<end];delta=np.diff(in_actual)
        multiples=np.maximum(1,np.rint(delta/nominal));period=float(np.median(delta/multiples))
        vsync=[]
        for t in query("SELECT DISTINCT t.id,t.name FROM counter_track t JOIN counter c ON c.track_id=t.id WHERE t.name='VSYNC-sf' OR t.name GLOB 'HW_VSYNC_[0-9]*' OR t.name='VsyncPeriod'"):
            rows=query(f"SELECT ts,value FROM counter WHERE track_id={t['id']} AND ts>={start} AND ts<{end} ORDER BY ts")
            dif=np.diff([r['ts'] for r in rows]);regular=dif[(dif>nominal*.8)&(dif<nominal*1.2)]
            vsync.append({'name':t['name'],'samples':len(rows),
                'regular_callback_period_ns':float(np.median(regular)) if len(regular) else None,
                'values':sorted({r['value'] for r in rows}) if t['name']=='VsyncPeriod' else None})
        expected_cycles=max(1,round(NS/period/60))
        cadence_changes=any(t['name']=='VsyncPeriod' and len(t['values'] or [])>1 for t in vsync)
        physical_empty=0;excess=0;gaps=[];cycle_hist=Counter()
        for a,b in zip(actual,actual[1:]):
            cycles=max(1,round((b-a)/period))
            if start<=a<b<end:cycle_hist[cycles]+=1
            physical_empty+=sum(start<=a+round(i*period)<end for i in range(1,cycles))
            if start<=a<b<end and cycles>expected_cycles:
                excess+=cycles-expected_cycles
                gaps.append({'previous_present_ns':a,'actual_present_ns':b,'window_s':(b-start)/NS,
                    'interval_ms':(b-a)/1e6,'physical_cycles':cycles,
                    'cycles_over_regular_game_cadence':cycles-expected_cycles,
                    'latch_deadline_visible':False,'latch_loss_verdict':'inconclusive'})

        rings=[]
        for m in marks:
            match=re.fullmatch(r'ReXGlue::Ring/(\d+)/([^/]+)/(\d+)',m['name'])
            if match:rings.append({**m,'ring_frame':int(match[1]),'stage':match[2],'detail':int(match[3])})
        swaps=[r for r in rings if r['stage']=='Swap'];gpu_frames=[m for m in marks if m['name'].startswith('ReXGlue::GpuFrame/')]
        gt=[m['ts'] for m in gpu_frames];completed=[]
        for s in swaps:
            i=bisect.bisect_left(gt,s['ts'])
            if i<len(gt) and gt[i]<s['ts']+s['dur']:
                completed.append({'ring_frame':s['ring_frame'],'gpu_frame':int(gpu_frames[i]['name'].split('/')[-1]),'ts':gt[i],'tid':s['tid']})
        late=[];frame_intervals=[]
        if completed:
            tid=completed[0]['tid']
            states=query(f"SELECT st.ts,st.dur,st.state FROM thread_state st JOIN thread t USING(utid) WHERE t.tid={tid} AND st.dur>0 ORDER BY st.ts")
            spans=defaultdict(list)
            for s in states:
                key='running_ms' if s['state']=='Running' else 'runnable_ms' if s['state'].startswith('R') else 'blocked_ms'
                spans[key].append((s['ts'],s['ts']+s['dur']))
            def state_times(a,b):
                r={k:intersect(a,b,spans[k]) for k in ('running_ms','runnable_ms','blocked_ms')}
                r['unobserved_ms']=max(0,(b-a)/1e6-sum(r.values()));return r
            scopes=[r for r in rings if r['tid']==tid]
            submits=[m for m in marks if m['tid']==tid and m['name']=='ReXGlue::vkQueueSubmitGuest']
            submit_ts=[s['ts'] for s in submits]
            guest_steps=[m for m in marks if m['name']=='SSF2T::FightStep']
            guest_spans=defaultdict(list)
            if guest_steps:
                guest_tid=guest_steps[0]['tid']
                for s in query(f"SELECT st.ts,st.dur,st.state FROM thread_state st JOIN thread t USING(utid) WHERE t.tid={guest_tid} AND st.dur>0 ORDER BY st.ts"):
                    key='running_ms' if s['state']=='Running' else 'runnable_ms' if s['state'].startswith('R') else 'blocked_ms'
                    guest_spans[key].append((s['ts'],s['ts']+s['dur']))
            # Select candidates by exit and entry so long captures do not scan
            # every earlier scope again for each slow frame.
            scope_ts=[s['ts'] for s in scopes]
            max_exit=[];latest=0
            for s in scopes:
                latest=max(latest,s['ts']+s['dur']);max_exit.append(latest)
            for prev,cur in zip(completed,completed[1:]):
                a,b=prev['ts'],cur['ts']
                if not start<=a<b<=end:continue
                row={**cur,'start_ns':a,'end_ns':b,'wall_ms':(b-a)/1e6,**state_times(a,b)}
                frame_intervals.append(row)
                deadline=a+round(BUDGET)
                nearby=scopes[bisect.bisect_right(max_exit,a):bisect.bisect_left(scope_ts,b)]
                active=[s for s in nearby if s['ts']<=deadline<s['ts']+s['dur']]
                active.sort(key=lambda s:s['depth'],reverse=True)
                si=bisect.bisect_right(submit_ts,deadline)-1
                driver=si>=0 and deadline<submits[si]['ts']+submits[si]['dur']
                leaf=active[0] if active else None
                phase='vkQueueSubmitGuest' if driver else leaf['stage'] if leaf else 'unmarked_command_processing'
                row['relative_overrun_ms']=max(0,(b-deadline)/1e6)
                row['first_relative_stage']=phase if b>deadline else 'within_relative_budget'
                if b-a<1.5*BUDGET:continue
                grouped=[]
                # Group scopes by stage. Nested/recursive inclusive spans are
                # retained as separate calls, not added as disjoint phases.
                for s in sorted(nearby,key=lambda s:s['ts']):
                    if s['ts']+s['dur']<=a or s['stage'] in ('Primary','Indirect','Packet3'):continue
                    l=max(a,s['ts']);r=min(b,s['ts']+s['dur'])
                    grouped.append({'stage':s['stage'],'detail':s['detail'],'entry_ns':s['ts'],
                        'exit_ns':s['ts']+s['dur'],'overlap_ms':(r-l)/1e6,**state_times(l,r)})
                late.append({**row,'relative_game_deadline_ns':deadline,
                    'first_relative_stage':phase,'active_ring_scopes':active,'phase_calls':grouped,
                    'guest_thread_same_interval':{k:intersect(a,b,guest_spans[k]) for k in ('running_ms','runnable_ms','blocked_ms')},
                    'guest_step_calls_overlapping_interval':[{'ts':s['ts'],'dur':s['dur']} for s in guest_steps if s['ts']<b and s['ts']+s['dur']>a],
                    'latch_deadline_visible':False,'latch_loss_verdict':'inconclusive'})
                ends=[]
                for s in nearby:
                    if s['stage']!='EndSubmission' or s['ts']+s['dur']<=a:continue
                    entry=max(a,s['ts']);exit=min(b,s['ts']+s['dur'])
                    inside=[q for q in submits if s['ts']<=q['ts']<s['ts']+s['dur']]
                    first_submit=inside[0]['ts'] if inside else None
                    ends.append({'entry_ns':s['ts'],'exit_ns':s['ts']+s['dur'],
                        'full_wall_ms':s['dur']/1e6,
                        'full_inside_function':state_times(s['ts'],s['ts']+s['dur']),
                        'entry_after_previous_frame_ms':(s['ts']-a)/1e6,
                        'accumulated_before_entry':state_times(a,entry),
                        'inside_function_clipped_to_frame':state_times(entry,exit),
                        'first_submit_ns':first_submit,
                        'before_first_submit':state_times(entry,min(exit,first_submit)) if first_submit and first_submit>entry else None,
                        'crossed_relative_deadline_before_submit':s['ts']<=deadline<s['ts']+s['dur'] and (first_submit is None or deadline<first_submit)})
                late[-1]['end_submission_calls']=ends
        with (d/'ring-frame-intervals.csv').open('w',newline='') as f:
            if frame_intervals:
                w=csv.DictWriter(f,fieldnames=list(frame_intervals[0]));w.writeheader();w.writerows(frame_intervals)

        # Image identity is carried by mailbox properties to PaintGuest, not
        # inferred from the most recently completed GPU frame.
        paints=[m for m in marks if m['name'].startswith('ReXGlue::PaintGuest/')]
        queues=[m for m in marks if m['name']=='ReXGlue::vkQueuePresent'];qt=[q['ts'] for q in queues]
        pt=[p['ts'] for p in paints]
        producer=[]
        for i,q in enumerate(queues):
            j=bisect.bisect_right(pt,q['ts'])-1
            paint=paints[j] if j>=0 and paints[j]['tid']==q['tid'] else None
            if paint and i>0 and paint['ts']<=queues[i-1]['ts']+queues[i-1]['dur']:paint=None
            producer.append({'ts':q['ts'],'image':int(paint['name'].split('/')[-1]) if paint else None})
        # A completely unique producer sequence proves every displayed buffer
        # contains a newly produced image, without guessing the latch mapping.
        # Include a one-second guard on both sides for in-flight buffers.
        guarded=[p for p in producer if start-NS<=p['ts']<end+NS]
        images=[p['image'] for p in guarded if p['image'] is not None]
        repeated=len(images)-len(set(images));unmarked=sum(p['image'] is None for p in guarded)
        unique_producer=bool(guarded) and repeated==0 and unmarked==0 and not errors
        new_bound={'method':'unique producer images with one-second guards; no temporal latch mapping required' if unique_producer else 'conservative bound from repeated/unmarked producer images, including guards',
            'guarded_present_calls':len(guarded),'repeated_producer_images':repeated,'unmarked_producer_images':unmarked,
            'exact_from_unique_producer':unique_producer,
            'new_image_count_lower_bound':max(0,len(in_actual)-repeated-unmarked),
            'new_image_count_upper_bound':len(in_actual)}
        for bound in ('lower','upper'):
            new_bound['rate_'+bound+'_per_s']=new_bound['new_image_count_'+bound+'_bound']/((end-start)/NS)
        acquires=query("SELECT name,ts,dur FROM slice WHERE name GLOB 'acquireNextBufferLocked *org.ssf2t*frame=*' AND dur>=0 ORDER BY ts")
        latches=query("SELECT name,ts FROM slice WHERE name GLOB 'latchBuffer *org.ssf2t*' ORDER BY ts")
        anchors=Counter()
        for a in acquires:
            a['buffer_id']=int(re.search(r'frame=(\d+)',a['name'])[1]);i=bisect.bisect_right(qt,a['ts'])-1
            if i>=0 and a['ts']<=queues[i]['ts']+queues[i]['dur']:anchors[a['buffer_id']-i]+=1
        offset=anchors.most_common(1)[0][0] if anchors else None
        by_buffer={a['buffer_id']:a for a in acquires};pt=[p['ts'] for p in paints];lt=[l['ts'] for l in latches]
        delivered=[];latch_use=Counter()
        for p in presents:
            i=bisect.bisect_right(lt,p['actual'])-1
            l=latches[i] if i>=0 and 0<p['actual']-lt[i]<max(period,BUDGET) else None
            buffer_id=int(l['name'].rsplit(' - ',1)[1]) if l else None
            qindex=buffer_id-offset if offset is not None and buffer_id is not None else -1
            q=queues[qindex] if 0<=qindex<len(queues) else None
            ac=by_buffer.get(buffer_id)
            anchor_ok=bool(q and ac and -100_000<=ac['ts']-q['ts']<period)
            j=bisect.bisect_right(pt,q['ts'])-1 if q else -1
            paint=paints[j] if j>=0 and paints[j]['tid']==q['tid'] else None
            if paint and qindex>0 and paint['ts']<=queues[qindex-1]['ts']+queues[qindex-1]['dur']:paint=None
            identity=int(paint['name'].split('/')[-1]) if paint and anchor_ok else None
            if l:latch_use[l['ts']]+=1
            delivered.append({'actual_present_ns':p['actual'],'buffer_id':buffer_id,'ring_frame':identity,
                'latch_ns':l['ts'] if l else None,'cpu_present_ns':q['ts'] if q else None,
                'anchor_valid':anchor_ok,'join':'buffer-ID acquire/queue anchor; temporal latch-to-present',
                'latch_deadline_visible':False})
        last=None;seen=set();new=[];all_new=[];duplicates=0;unknown=0
        for p in delivered:
            identity=p['ring_frame'];inside=start<=p['actual_present_ns']<end
            if identity is None:
                if inside:unknown+=1
                continue
            unique=identity not in seen;seen.add(identity)
            if unique:all_new.append(p['actual_present_ns'])
            if inside:
                if unique:new.append(p['actual_present_ns'])
                else:duplicates+=1
            last=identity
        # For an exact unique producer sequence, use the actual SurfaceFlinger
        # presentation timestamps for delivery gaps. The temporal ID join is
        # still exported for inspection but cannot invent duplicate images.
        if unique_producer:all_new=actual
        guest_empty=0;guest_excess=0;guest_gaps=[]
        for a,b in zip(all_new,all_new[1:]):
            cycles=max(1,round((b-a)/period))
            guest_empty+=sum(start<=a+round(i*period)<end for i in range(1,cycles))
            if start<=a<b<end and cycles>expected_cycles:
                guest_excess+=cycles-expected_cycles
                related=[r for r in frame_intervals if a-2*BUDGET<=r['end_ns']<=b+2*BUDGET]
                guest_gaps.append({'previous_new_image_ns':a,'new_image_ns':b,
                    'window_s':(b-start)/NS,'interval_ms':(b-a)/1e6,'physical_cycles':cycles,
                    'nearby_late_ring_frames':[r['ring_frame'] for r in related],
                    'first_relative_stages':[r['first_relative_stage'] for r in related],
                    'ring_frame_contexts':related,
                    'association':'temporal, not proof of a latch miss',
                    'latch_deadline_visible':False,'latch_loss_verdict':'inconclusive'})
        with (d/'presented-guest-images.csv').open('w',newline='') as f:
            if delivered:
                w=csv.DictWriter(f,fieldnames=list(delivered[0]));w.writeheader();w.writerows(delivered)
        segments=[]
        for a in range(start,end,60*NS):
            b=min(a+60*NS,end);sv=[s for s in valid if a<=s['ts']<b]
            sd=np.diff([x for x in actual if a<=x<b])
            sp=float(np.median(sd/np.maximum(1,np.rint(sd/nominal)))) if len(sd) else None
            segments.append({'offset_s':(a-start)/NS,'duration_s':(b-a)/NS,
                'fight_step_calls':sum(a<=s['ts']<b for s in sampled),
                'logical_guest_advances':sum(a<=x<b for x in ids),
                'logical_guest_advances_per_s':sum(a<=x<b for x in ids)/((b-a)/NS),
                'logical_guest_frames':rate(ids,a,b),
                'render_closures':rate(gt,a,b),
                'auxiliary_phase_net_advances':sum(s['tick_delta'] for s in sv),
                'calls_without_auxiliary_phase_advance':sum(s['tick_delta']==0 for s in sv),
                'presentations':rate(actual,a,b),
                'presentation_deficit_vs_60':round((b-a)/NS*60)-sum(a<=x<b for x in actual),
                'measured_panel_grid_hz':NS/sp if sp else None,
                'gaps_over_regular_cadence':sum(a<=g['actual_present_ns']<b for g in gaps)})
        result={'window_start_ns':start,'window_end_ns':end,'window_seconds':(end-start)/NS,
            'simulation':simulation,'raw_presentations':rate(actual,start,end),
            'render_closures':rate(gt,start,end),
            'cpu_vulkan_present_calls':rate(qt,start,end),
            'guest_VdSwap_calls':rate([m['ts'] for m in marks if m['name']=='SSF2T::VdSwap'],start,end),
            'new_image_presentations':new_bound,
            'temporal_estimated_new_guest_images':rate(new,start,end),'temporal_unknown_image_presentations':unknown,
            'temporal_duplicate_image_presentations':duplicates,'paint_guest_markers':len(paints),
            'presentation_identity_join':{'anchors':dict(anchors),'offset':offset,
                'duplicate_latch_associations':sum(v-1 for v in latch_use.values()),
                'actual_to_latch_is_temporal':True},
            'panel':{'reported_period_ns':nominal,'measured_grid_period_ns':period,'measured_grid_hz':NS/period,'vsync':vsync},
            'cadence_changes_detected':cadence_changes,
            'single_grid_estimate':{'physical_empty_cycles':physical_empty,'excess_cycles':excess,'cycles_histogram':dict(cycle_hist),'regular_cycles':expected_cycles,'valid_for_entire_capture':not cadence_changes},
            'physical_cycles_without_new_buffer':None if cadence_changes else physical_empty,
            'regular_physical_cycles_per_game_frame':None if cadence_changes else expected_cycles,
            'presentation_interval_physical_cycles_histogram':None if cadence_changes else dict(cycle_hist),
            'excess_cycles_over_regular_game_cadence':None if cadence_changes else excess,'delivery_gaps':gaps,
            'physical_cycles_without_new_guest_image':None if cadence_changes else guest_empty,
            'excess_cycles_without_new_guest_image':None if cadence_changes else guest_excess,
            'guest_image_delivery_gaps':guest_gaps,
            'new_guest_image_deficit_vs_60_bounds':[round((end-start)/NS*60)-new_bound['new_image_count_upper_bound'],round((end-start)/NS*60)-new_bound['new_image_count_lower_bound']],
            'ring_frame_markers':len(swaps),'late_ring_frames':late,
            'first_relative_stages':dict(Counter(f['first_relative_stage'] for f in late)),
            'presentation_deficit_vs_60':round((end-start)/NS*60)-len(in_actual),
            'trace_errors':errors,
            'app_frame_timeline_slices':query("SELECT layer_name,count(*) AS count FROM actual_frame_timeline_slice WHERE layer_name GLOB '*org.ssf2t*' GROUP BY layer_name"),
            'gpu_query_markers':sum(m['name'].startswith(('ReXGlue::GpuSubmission/','ReXGlue::GpuPass/')) for m in marks),
            'segments':segments,
            'limitations':['Logical guest frames are unique kFrameCounter IDs, incremented by the outer guest fight loop, not by instrumentation.',
                'work+28 is an auxiliary phase byte, decremented during hitstop; it cannot alone prove a no-op simulation call.',
                'Pace counts internal scheduler passes. All guest counters are read only. Changed-work results are unknown.',
                'Physical 120-Hz repeat cycles are normal for 60-Hz game output and are separated from excess delivery gaps.',
                'Relative game deadline is previous render closure +1/60 s, not a visible latch deadline.',
                'Exact new-image counts use a unique producer sequence. If producer images repeat, report count bounds.',
                'Per-buffer identity export uses a temporal latch/present join; it must not be used as a latch-loss verdict.']}
        if cadence_changes:
            result['limitations'].append('VsyncPeriod changes within this window. Single-grid gaps/cycle estimates are provisional; use panel-cadence-segments.json for mode-specific counts and retain boundary intervals as inconclusive.')
        (d/'ring-results.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
        print(json.dumps({k:v for k,v in result.items() if k not in ('late_ring_frames','delivery_gaps','guest_image_delivery_gaps')},indent=2))

if __name__=='__main__':main()
