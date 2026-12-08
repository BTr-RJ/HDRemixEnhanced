"""Join RXRD0002 producer publications, worker events and Vulkan CPU calls."""
import argparse,bisect,csv,gzip,json,statistics
from collections import Counter,defaultdict
from pathlib import Path


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('decoded',type=Path)
    a=ap.parse_args();d=a.decoded
    summary=json.loads((d/'summary.json').read_text())
    assert summary['schema']==2 and summary['pid'] and summary['all_calls']
    def load(name):return json.load(gzip.open(d/(name+'.json.gz'),'rt'))
    events=load('ring-events');execs=load('executes');calls=load('vulkan-calls');commands=load('ordered-commands')
    pid=summary['pid'];frames={f['frame']:f for f in summary['frames']}
    assert all(v['pid']==pid for v in events+execs+calls)
    arrivals={};contexts=defaultdict(list);gpu_events=[]
    for e in events:
        if e['kind'] in (1,7):
            seq=e['arrival_sequence'];value=tuple(e['words'][1:])
            assert e['publish_before_ns']<=e['publish_after_ns']
            if seq in arrivals:assert tuple(arrivals[seq]['words'][1:])==value
            else:arrivals[seq]=e
        elif e['kind']==6:contexts[e['frame'],e['execute']].append(e)
        else:gpu_events.append(e)
    gpu_events.sort(key=lambda e:e['timestamp_ns']);gpu_ts=[e['timestamp_ns'] for e in gpu_events]
    first_exec={};by_frame=defaultdict(list);timeline=[];missing=[]
    for ex in execs:
        fid=ex['frame'];first_exec.setdefault(fid,ex);seq=ex['arrival_sequence'];arrival=arrivals.get(seq)
        ctx=[e for e in contexts[fid,ex['execute']] if e['arrival_sequence']==seq]
        row=dict(pid=pid,frame=fid,execute=ex['execute'],execute_start_ns=ex['start_ns'],
            raw_copy_ns=ex['raw_copy_ns'],primary_observed_ns=ex['primary_observed_ns'],arrival_sequence=seq,
            arrival_before_ns=arrival['publish_before_ns'] if arrival else None,
            arrival_after_ns=arrival['publish_after_ns'] if arrival else None,
            producer_tid=arrival['producer_tid'] if arrival else None,
            write_pointer=ctx[-1]['write_pointer'] if ctx else None,
            ring_empty_enter_ns=None,ring_empty_exit_ns=None,publication_to_primary_min_ms=None,
            publication_to_primary_max_ms=None,publication_to_empty_exit_min_ms=None,
            publication_to_empty_exit_max_ms=None,empty_exit_to_execute_ms=None)
        if arrival and ctx:
            assert row['write_pointer']==arrival['write_pointer']
            assert arrival['publish_before_ns']<=ex['primary_observed_ns']<=ex['start_ns']
            p=ex['primary_observed_ns'];lo=arrival['publish_before_ns'];hi=arrival['publish_after_ns']
            row['publication_to_primary_min_ms']=max(0,p-hi)/1e6
            row['publication_to_primary_max_ms']=(p-lo)/1e6
            # A RingEmpty exit belongs to this primary batch only if no previous
            # primary batch intervenes. Already-queued batches need no idle exit.
            recent=gpu_events[:bisect.bisect_right(gpu_ts,p)]
            previous=[e for e in recent if e['kind'] in (3,4) and e['timestamp_ns']<p]
            if previous and previous[-1]['kind']==3:
                exit=previous[-1]
                if exit['write_pointer']==row['write_pointer'] and exit['reason_flags']==1:
                    enter=[e for e in recent if e['kind']==2 and e['timestamp_ns']<=exit['timestamp_ns']]
                    row['ring_empty_exit_ns']=exit['timestamp_ns']
                    row['ring_empty_enter_ns']=enter[-1]['timestamp_ns'] if enter else None
                    row['empty_exit_to_execute_ms']=(ex['start_ns']-exit['timestamp_ns'])/1e6
                    row['publication_to_empty_exit_min_ms']=max(0,exit['timestamp_ns']-hi)/1e6
                    row['publication_to_empty_exit_max_ms']=(exit['timestamp_ns']-lo)/1e6
        else:missing.append(dict(frame=fid,execute=ex['execute'],arrival_sequence=seq))
        timeline.append(row)
    for c in calls:by_frame[c['frame']].append(c)
    def grouped(fid):
        out=defaultdict(lambda:dict(calls=0,cpu_ms=0,wall_ms=0))
        for c in by_frame[fid]:
            v=out[c['name']];v['calls']+=1;v['cpu_ms']+=c['cpu_ns']/1e6;v['wall_ms']+=c['wall_ns']/1e6
        return dict(out)
    grouped_frames={fid:grouped(fid) for fid in frames}
    # Match a call only by Execute ordinal, API and full argument payload, with
    # identical occurrence count. Aggregate comparisons remain separately labeled.
    keys=defaultdict(list)
    for c in commands:keys[c['frame'],c['execute'],c['name'],json.dumps(c['args'],sort_keys=True)].append(c)
    cases=[];recurring=Counter()
    for fid in summary['slow_ids']:
        neighbors=[n for n,f in frames.items() if n!=fid and abs(n-fid)<=summary['neighbors']
                   and not f['flags'] and f['wall_ms'] is not None and 14<=f['wall_ms']<=20]
        names=set(grouped_frames[fid]).union(*(set(grouped_frames[n]) for n in neighbors))
        table=[]
        for name in names:
            v=grouped_frames[fid].get(name,dict(calls=0,cpu_ms=0,wall_ms=0))
            med={k:statistics.median(grouped_frames[n].get(name,{}).get(k,0) for n in neighbors)
                 if neighbors else None for k in v}
            delta={k:v[k]-med[k] if neighbors else None for k in v}
            table.append(dict(api=name,slow=v,neighbor_median=med,excess=delta))
            if neighbors and delta['cpu_ms']>.2:recurring[name]+=1
        table.sort(key=lambda x:x['excess']['cpu_ms'] if neighbors else 0,reverse=True)
        peaks=sorted((c for c in commands if c['frame']==fid and 'vk_call' in c),key=lambda x:x['vk_call']['cpu_ns'],reverse=True)[:10]
        matches=[]
        for c in peaks:
            key=c['execute'],c['name'],json.dumps(c['args'],sort_keys=True)
            same=keys[(fid,*key)];ordinal=same.index(c);controls=[]
            for n in neighbors:
                candidates=keys[(n,*key)]
                if len(candidates)==len(same):
                    other=candidates[ordinal];controls.append(dict(frame=n,command=other['command'],**other['vk_call']))
            matches.append(dict(call=c,controls=controls,
                neighbor_median_cpu_ns=statistics.median(x['cpu_ns'] for x in controls) if controls else None))
        cases.append(dict(frame=fid,frame_wall_ms=frames[fid]['wall_ms'],neighbors=sorted(neighbors),
            timeline=[x for x in timeline if x['frame']==fid],api_comparison=table,peak_calls=matches))
    with (d/'producer-to-execute.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(timeline[0]) if timeline else ['pid','frame']);w.writeheader();w.writerows(timeline)
    result=dict(pid=pid,selected_frames=len(frames),slow_ids=summary['slow_ids'],vulkan_calls=len(calls),
        producer_publications=len(arrivals),executions=len(execs),missing_arrival_links=missing,
        archive_overwrites=summary['archive_overwrites'],arrival_journal_lost=summary['arrival_journal_lost'],
        frame_flags={fid:f['flags'] for fid,f in frames.items() if f['flags']},
        recurring_api_cpu_excess_over_0_2ms=dict(recurring),cases=cases,
        actionable_correction_established=False,
        limitations=['CPU timings include clock overhead and instrumentation can change pacing.',
            'Publication is bracketed around the atomic write pointer store; producer frame IDs are never guessed.',
            'Batch/arrival links use recorded sequence, pointer and timestamps within this PID.',
            'A shared batch may span frames; absent RingEmpty exit is valid for already-queued work.',
            'Aggregate API excess does not prove redundant work or identical arguments.',
            'No GPU execution timings or latch deadline verdicts.'])
    (d/'causal-review.json').write_text(json.dumps(result,indent=2))
    print(json.dumps({k:v for k,v in result.items() if k not in ('cases','limitations')},indent=2))


if __name__=='__main__':main()
