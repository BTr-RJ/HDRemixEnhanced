"""Review recorded boundaries and strictly align matching openings in nearby frames."""
import argparse,csv,gzip,json,statistics
from collections import Counter,defaultdict
from pathlib import Path

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('decoded',type=Path);ap.add_argument('--sources',type=Path)
    a=ap.parse_args();d=a.decoded
    summary=json.loads((d/'summary.json').read_text())
    commands=json.load(gzip.open(d/'ordered-commands.json.gz','rt'))
    frame_info={f['frame']:f for f in summary['frames']}
    by_key={(q['frame'],q['offset']):q for q in commands}
    by_frame=defaultdict(list)
    for i,q in enumerate(commands):q['index']=i;by_frame[q['frame']].append(q)
    source_ids=defaultdict(list)
    if a.sources:
        for p in a.sources.rglob('*.cpp'):
            h=2166136261
            for x in p.name.encode():h=((h^x)*16777619)&0xffffffff
            source_ids[h].append(p)
    def site(file_id,line):
        return [dict(file=str(p.relative_to(a.sources)),line=line,
                     excerpt='\n'.join(p.read_text().splitlines()[max(0,line-2):line+1]))
                for p in source_ids[file_id] if 0<line<=len(p.read_text().splitlines())]
    stack={};end_begin={};openings=[];classifications=Counter();adjacent=[]
    for q in commands:
        key=q['frame'],q['execute']
        if q['name']=='VkBeginRendering':
            assert key not in stack,'Unclosed rendering scope'
            stack[key]=q;openings.append(q)
        elif q['name']=='VkEndRendering':
            assert key in stack,'End without Begin in exported execution'
            end_begin[q['frame'],q['offset']]=stack.pop(key)
    assert not stack,'Truncated rendering scope'
    def analyze(q):
        t=q['timing'];ek=t['previous_end_frame'],t['previous_end_offset']
        end=by_key.get(ek);prev=end_begin.get(ek)
        same_execute=bool(end and end['frame']==q['frame'] and end['execute']==q['execute'])
        between=commands[end['index']+1:q['index']] if end else []
        identical_vk=bool(prev and prev['args']==q['args'])
        identical_framebuffer=bool(prev and prev['boundary']['framebuffer']==q['boundary']['framebuffer'])
        identical=identical_vk and identical_framebuffer
        outside=[x for x in between if x['name'] in ('VkPipelineBarrier','VkCopyBuffer',
                  'VkCopyBufferToImage','VkCopyImage','VkDispatch','VkClearColorImage')]
        if not end:kind='previous end outside retained context'
        elif not same_execute:kind='different ExecuteDeferred/submission'
        elif not identical_vk:kind='Vulkan render info changed'
        elif not between:kind='adjacent identical scopes: candidate for semantic validation'
        elif outside:kind='intervening barriers/copy/dispatch: no redundant reopen established'
        else:kind='other intervening commands: unresolved'
        valid=not summary['archive_overwrites'] and not summary['view_mapping_overflow'] and not frame_info[q['frame']]['flags']
        return dict(frame=q['frame'],execute=q['execute'],command=q['command'],offset=q['offset'],
            cpu_us=t['cpu_ns']/1000,wall_us=t['wall_ns']/1000,
            previous_end_reason=t['previous_end_reason'],
            previous_end_site=site(t['previous_end_file_id'],t['previous_end_line']),
            opening_site=site(q['boundary']['site_file_id'],q['boundary']['site_line']),
            same_execute=same_execute,identical_render_info_and_framebuffer=identical,
            identical_vulkan_render_info=identical_vk,same_framebuffer_cache_entry=identical_framebuffer,
            previous_end=ek,previous_begin_offset=prev['offset'] if prev else None,
            intervening_command_counts=dict(Counter(x['name'] for x in between)),
            dependencies=[{k:x[k] for k in ('frame','execute','command','offset','name','args')} for x in outside],
            classification=kind,complete_frame_storage=valid)
    analyzed={}
    for q in openings:
        x=analyze(q);analyzed[q['frame'],q['offset']]=x;classifications[x['classification']]+=1
        if x['classification'].startswith('adjacent identical'):adjacent.append(x)
    def match_key(q):
        return json.dumps(dict(execute=q['execute'],source=q['boundary']['source'],
            file=q['boundary']['site_file_id'],line=q['boundary']['site_line'],
            framebuffer=q['boundary']['framebuffer'],render=q['args']),sort_keys=True)
    matches=defaultdict(list)
    for q in openings:matches[q['frame'],match_key(q)].append(q)
    cases=[];table=[]
    for slow in summary['slow_ids']:
        ops=[q for q in by_frame[slow] if q['name']=='VkBeginRendering']
        if not ops:continue
        peak=max(ops,key=lambda x:x['timing']['cpu_ns'])
        key=match_key(peak);same=matches[slow,key];ordinal=same.index(peak)
        controls=[];unmatched=[]
        for fid in sorted(frame_info):
            fi=frame_info[fid]
            if abs(fid-slow)>summary['neighbors'] or fid==slow or fi['slow'] or fi['flags']:continue
            if fi['wall_ms'] is None or not 14<=fi['wall_ms']<=20:continue
            ms=matches.get((fid,key),[])
            if len(ms)!=len(same):unmatched.append(dict(frame=fid,reason='different matching occurrence count',count=len(ms)));continue
            other=ms[ordinal]
            ox=analyzed[fid,other['offset']]
            controls.append(dict(frame=fid,command=other['command'],offset=other['offset'],
                cpu_us=other['timing']['cpu_ns']/1000,wall_us=other['timing']['wall_ns']/1000,
                opening=other,boundary_analysis=ox))
        x=analyzed[slow,peak['offset']]
        case=dict(frame=slow,frame_wall_ms=frame_info[slow]['wall_ms'],most_expensive=peak,
            boundary_analysis=x,matching_controls=controls,unmatched_controls=unmatched,
            comparison_method='Same Execute ordinal, source site, framebuffer, full render info including views; same occurrence count and ordinal within each frame.',
            control_median_cpu_us=statistics.median(c['cpu_us'] for c in controls) if controls else None)
        cases.append(case)
        table.append(dict(frame=slow,frame_wall_ms=case['frame_wall_ms'],execute=peak['execute'],
            command=peak['command'],cpu_us=x['cpu_us'],wall_us=x['wall_us'],
            previous_end_reason=x['previous_end_reason'],same_execute=x['same_execute'],
            identical_render_info=x['identical_vulkan_render_info'],
            same_framebuffer_cache_entry=x['same_framebuffer_cache_entry'],
            classification=x['classification'],matching_controls=len(controls),
            control_median_cpu_us=case['control_median_cpu_us']))
    result=dict(slow_cases=len(cases),opening_count=len(openings),classifications=dict(classifications),
        adjacent_identical_candidates=adjacent,cases=cases,
        storage_issues=dict(archive_overwrites=summary['archive_overwrites'],view_mapping_overflow=summary['view_mapping_overflow'],
            frame_flags={f['frame']:f['flags'] for f in summary['frames'] if f['flags']}),
        decision='A candidate requires semantic validation before any change. Barriers/copies/dispatches are preserved as dependencies, not presumed dispensable.',
        limitations=['Different argument payloads or occurrence counts prevent strict neighbor alignment.',
            'The raw stream preserves all command payloads; this review only decodes the documented command families.',
            'No rendering correction or A/B is performed by this analyzer.'])
    (d/'boundary-review.json').write_text(json.dumps(result,indent=2))
    if table:
        with (d/'slow-opening-comparison.csv').open('w',newline='') as f:
            w=csv.DictWriter(f,fieldnames=list(table[0]));w.writeheader();w.writerows(table)
    print(json.dumps({k:v for k,v in result.items() if k not in ('cases','adjacent_identical_candidates')},indent=2))
    print('adjacent_candidates',len(adjacent))

if __name__=='__main__':main()
