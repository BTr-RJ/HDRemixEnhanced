"""Decode bounded RXRD0001/2 captures. CPU times are never GPU execution times."""
import argparse, bisect, csv, gzip, json, struct
from collections import Counter
from pathlib import Path

NAMES=['VkBeginRenderPass','VkBeginQuery','VkBindDescriptorSets','VkBindIndexBuffer',
       'VkBindPipeline','VkBindVertexBuffers','VkClearAttachments','VkClearColorImage',
       'VkCopyBuffer','VkCopyBufferToImage','VkCopyImage','VkCopyQueryPoolResults',
       'VkDispatch','VkDraw','VkDrawIndexed','VkEndQuery','VkEndRenderPass',
       'VkBeginRendering','VkEndRendering','VkPipelineBarrier','VkPushConstants',
       'VkResetQueryPool','WriteProfileTimestamp','VkSetBlendConstants','VkSetDepthBias',
       'VkSetScissor','VkSetStencilCompareMask','VkSetStencilReference','VkSetStencilWriteMask','VkSetViewport']
REASONS={0:'unobserved',1:'explicit EndRenderPass',2:'pending barriers',
         3:'forced outside rendering',4:'framebuffer change'}

def attachment(p,off):
    s,next_,view,layout,resolve_mode,resolve_view,resolve_layout,load,store,*clear=struct.unpack_from('<I4xQQIIQIII4I4x',p,off)
    assert next_==0
    return dict(view=view,layout=layout,resolve_mode=resolve_mode,resolve_view=resolve_view,
                resolve_layout=resolve_layout,load=load,store=store,clear_bits=clear)

def payload(name,p):
    if name=='VkBeginRendering':
        flags,x,y,w,h,layers,mask,count,depth,stencil=struct.unpack_from('<IiiIIIII??2x',p)
        off=40;ats=[]
        for role in [f'color{i}' for i in range(count)]+(['depth'] if depth else [])+(['stencil'] if stencil else []):
            ats.append(dict(role=role,**attachment(p,off)));off+=72
        assert off==len(p)
        return dict(flags=flags,area=[x,y,w,h],layers=layers,view_mask=mask,attachments=ats)
    if name=='VkPipelineBarrier':
        src,dst,flags,mem,buf,img=struct.unpack_from('<6I',p);off=24
        ms=[];bs=[];ims=[]
        for _ in range(mem):
            s,n,sa,da=struct.unpack_from('<I4xQII',p,off);assert not n
            ms.append(dict(src_access=sa,dst_access=da));off+=24
        for _ in range(buf):
            s,n,sa,da,sq,dq,b,offset,size=struct.unpack_from('<I4xQIIIIQQQ',p,off);assert not n
            bs.append(dict(src_access=sa,dst_access=da,src_queue=sq,dst_queue=dq,buffer=b,offset=offset,size=size));off+=56
        for _ in range(img):
            s,n,sa,da,old,new,sq,dq,image,*sub=struct.unpack_from('<I4xQ6IQ5I4x',p,off);assert not n
            ims.append(dict(src_access=sa,dst_access=da,old_layout=old,new_layout=new,
                            src_queue=sq,dst_queue=dq,image=image,subresource=sub));off+=72
        assert off==len(p)
        return dict(src_stages=src,dst_stages=dst,flags=flags,memory=ms,buffers=bs,images=ims)
    if name=='VkClearAttachments':
        na,nr=struct.unpack_from('<II',p);off=8
        ats=[];rects=[]
        for _ in range(na):
            aspect,index,*clear=struct.unpack_from('<6I',p,off);off+=24
            ats.append(dict(aspect=aspect,color_index=index,clear_bits=clear))
        for _ in range(nr):rects.append(list(struct.unpack_from('<ii4I',p,off)));off+=24
        assert off==len(p)
        return dict(attachments=ats,rectangles=rects)
    if name=='VkCopyBuffer':
        src,dst,count=struct.unpack_from('<QQI',p);off=24;regions=[]
        for _ in range(count):regions.append(list(struct.unpack_from('<3Q',p,off)));off+=24
        assert off==len(p)
        return dict(src=src,dst=dst,regions=regions)
    if name=='VkCopyBufferToImage':
        src,dst,layout,count=struct.unpack_from('<QQII',p);off=24;regions=[]
        for _ in range(count):
            regions.append(list(struct.unpack_from('<Q6I3i3I',p,off)));off+=56
        assert off==len(p)
        return dict(src=src,dst=dst,layout=layout,regions=regions)
    if name in ('VkDispatch','VkDraw','VkDrawIndexed'):
        return dict(words=list(struct.unpack('<'+'I'*(len(p)//4),p)))
    return dict(raw_hex=p.hex())

class Reader:
    def __init__(self,p):self.data=p.read_bytes();self.pos=0
    def take(self,n):
        if n<0 or self.pos+n>len(self.data):raise ValueError('Truncated render-ring file')
        x=self.data[self.pos:self.pos+n];self.pos+=n;return x
    def words(self,n):return struct.unpack('<'+'Q'*n,self.take(n*8))

def decode(path):
    r=Reader(path);magic=r.take(8);assert magic in (b'RXRD0001',b'RXRD0002')
    version,count,overwritten,closed,neighbors,maxbytes,maxmeta,maxtimings,nviews,view_overflow=r.words(10)
    assert version in (1,2) and magic==f'RXRD000{version}'.encode() and count<=96 and nviews<=512
    pid,maxcalls,maxevents,arrival_lost,all_calls,reserved=r.words(6) if version==2 else (None,0,0,0,0,0)
    views=[r.words(16) for _ in range(nviews)]
    frames=[];all_commands=[];begins=[];all_vk_calls=[];all_events=[];all_executes=[]
    for _ in range(count):
        frame,start,end,nbytes,nmeta,ntiming,nexec,flags,slow,selection_ns=r.words(10)
        ncalls,nevents,empty_wall,empty_cpu=r.words(4) if version==2 else (0,0,0,0)
        assert ncalls<=maxcalls and nevents<=maxevents
        assert nbytes<=maxbytes and nmeta<=maxmeta and ntiming<=maxtimings and nexec<=16
        raw=r.take(nbytes);meta={m[0]:m for m in (r.words(8) for _ in range(nmeta))}
        timings={t[0]:t for t in (r.words(12) for _ in range(ntiming))}
        executes=[r.words(8) for _ in range(nexec)]
        vk_calls=[r.words(8) for _ in range(ncalls)]
        events=[r.words(8) for _ in range(nevents)]
        by_offset={c[0]:c for c in vk_calls};assert len(by_offset)==len(vk_calls)
        for e in events:
            q=dict(pid=pid,frame=frame,kind=e[0],words=list(e),timestamp_ns=e[1])
            if e[0] in (1,7):q.update(publish_before_ns=e[1],publish_after_ns=e[2],arrival_sequence=e[3],write_pointer=e[4],producer_tid=e[5])
            elif e[0] in (2,3,4,5):q.update(read_pointer=e[2],write_pointer=e[3],reason_flags=e[4])
            elif e[0]==6:q.update(execute=e[2],command_buffer=e[3],write_pointer=e[4],primary_observed_ns=e[5],arrival_sequence=e[6])
            elif e[0]==8:q.update(execute=e[2],command_buffer=e[3])
            else:raise ValueError('Unknown ring event kind')
            all_events.append(q)
        f=dict(frame=frame,start_ns=start,end_ns=end,wall_ms=(end-start)/1e6 if start else None,
               flags=flags,slow=bool(slow),selection_copy_ns=selection_ns,
               raw_copy_ns=sum(e[5] for e in executes),commands=0,begin_calls=0,
               vulkan_calls=ncalls,ring_events=nevents,empty_clock_wall_ns=empty_wall,
               empty_clock_cpu_ns=empty_cpu,clock_calibration_samples=nexec*8 if all_calls else 0)
        assert bool(slow)==bool(start and end-start>25000000)
        for execute in executes:
            off,cb,length,ts,ordinal,copy_ns,*unused=execute
            all_executes.append(dict(pid=pid,frame=frame,execute=ordinal,command_buffer=cb,
                raw_offset=off,raw_length=length,start_ns=ts,raw_copy_ns=copy_ns,
                arrival_sequence=unused[0] if version==2 else None,primary_observed_ns=unused[1] if version==2 else None))
            finish=off+length;cmd_ordinal=0
            while off<finish:
                cmd,elements=struct.unpack_from('<II',raw,off);assert cmd<len(NAMES)
                size=elements*8;assert off+8+size<=finish
                cmd_ordinal+=1
                name=NAMES[cmd];p=raw[off+8:off+8+size]
                q=dict(frame=frame,execute=ordinal,command_buffer=cb,command=cmd_ordinal,
                       offset=off,name=name,args=payload(name,p))
                if off in by_offset:
                    c=by_offset[off];assert c[1]==cmd_ordinal and c[2]==cmd and c[6]==ordinal
                    assert 0<=c[5]<=c[4]-c[3] and c[3]>=ts+copy_ns
                    q['vk_call']=dict(start_ns=c[3],end_ns=c[4],wall_ns=c[4]-c[3],cpu_ns=c[5])
                    all_vk_calls.append(dict(pid=pid,frame=frame,execute=ordinal,command=cmd_ordinal,
                        offset=off,name=name,**q['vk_call']))
                elif all_calls and not flags:raise ValueError(f'Missing Vulkan call {frame}/{ordinal}/{cmd_ordinal}')
                if name in ('VkBeginRendering','VkEndRendering'):
                    assert off in meta,(frame,off,'missing boundary provenance')
                    m=meta[off];q['boundary']=dict(kind=m[1],framebuffer=m[2],framebuffer_handle=m[3],
                        reason=REASONS[m[4]],site_file_id=m[5],site_line=m[6],source=m[7])
                if name=='VkBeginRendering':
                    assert off in timings,(frame,off,'missing opening duration')
                    t=timings[off];assert t[1]==cmd_ordinal and t[2]==cb and t[11]==ordinal
                    assert 0<=t[5]<=t[4]-t[3]
                    q['timing']=dict(start_ns=t[3],end_ns=t[4],cpu_ns=t[5],wall_ns=t[4]-t[3],
                        previous_end_frame=t[6],previous_end_offset=t[7],previous_end_reason=REASONS[t[8]],
                        previous_end_file_id=t[9],previous_end_line=t[10])
                    for at in q['args']['attachments']:
                        matches=[v for v in views if v[0]==at['view'] and v[11]<=t[3]]
                        if matches:
                            v=max(matches,key=lambda x:x[11]);at['image_provenance']=dict(image=v[1],format=v[2],samples=v[3],
                                subresource=list(v[4:9]),width=v[9],height=v[10],created_ns=v[11])
                        elif at['view']:at['image_provenance']=None
                    begins.append(q);f['begin_calls']+=1
                all_commands.append(q);f['commands']+=1;off+=8+size
            assert off==finish
        frames.append(f)
        if all_calls and not flags:assert f['commands']==ncalls
    assert r.take(8)==b'COMPLETE' and r.pos==len(r.data),'Incomplete export or trailing data'
    ids=[x['frame'] for x in frames];assert len(ids)==len(set(ids)) and ids==sorted(ids)
    slow_ids=[f['frame'] for f in frames if f['slow']]
    if not overwritten:assert all(any(abs(f['frame']-s)<=neighbors for s in slow_ids) for f in frames)
    return dict(schema=version,pid=pid,all_calls=bool(all_calls),arrival_journal_lost=arrival_lost,
                selected_frames=count,closed_frames=closed,archive_overwrites=overwritten,
                view_mapping_overflow=view_overflow,view_mappings=nviews,neighbors=neighbors,
                slow_ids=slow_ids,frames=frames,openings=begins,commands=all_commands,
                vulkan_calls=all_vk_calls,ring_events=all_events,executes=all_executes)

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('binary',type=Path)
    ap.add_argument('--output',type=Path);a=ap.parse_args();out=a.output or a.binary.with_suffix('')
    out.mkdir(exist_ok=True,parents=True);data=decode(a.binary)
    with gzip.open(out/'ordered-commands.json.gz','wt',encoding='utf-8') as f:json.dump(data['commands'],f)
    for key in ('vulkan_calls','ring_events','executes'):
        with gzip.open(out/(key.replace('_','-')+'.json.gz'),'wt',encoding='utf-8') as f:json.dump(data[key],f)
    (out/'openings.json').write_text(json.dumps(data['openings'],indent=2))
    with (out/'frames.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(data['frames'][0]) if data['frames'] else ['frame']);w.writeheader();w.writerows(data['frames'])
    ids={f['frame'] for f in data['frames']}
    issues=[]
    for sid in data['slow_ids']:
        available=sorted(n for n in ids if abs(n-sid)<=data['neighbors'])
        missing=[n for n in range(sid-data['neighbors'],sid+data['neighbors']+1) if n not in ids]
        frames=[f for f in data['frames'] if f['frame'] in available]
        ops=[o for o in data['openings'] if o['frame']==sid]
        issues.append(dict(frame=sid,available_neighbors=available,missing_neighbors=missing,
            overflow_or_partial_frames=[f['frame'] for f in frames if f['flags']],
            most_expensive_opening=max(ops,key=lambda x:x['timing']['cpu_ns']) if ops else None))
    summary={k:v for k,v in data.items() if k not in ('commands','openings','vulkan_calls','ring_events','executes')}
    summary.update(opening_count=len(data['openings']),command_count=len(data['commands']),cases=issues,
        limits=['CPU-side Vulkan call duration includes clock overhead; it is not GPU execution time.',
               'Absence of an obvious dependency does not prove removal safe.',
               'Archive overwrites, partial frames, unknown view provenance or missing neighbors prevent a complete boundary audit.'])
    (out/'summary.json').write_text(json.dumps(summary,indent=2))
    print(json.dumps({k:v for k,v in summary.items() if k not in ('frames','cases')},indent=2))

if __name__=='__main__':main()
