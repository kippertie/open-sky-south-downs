"""Bake the seekable national population timetable, called from activity/roads.
Only immutable compiled local parameters are installed. For provenance and
validation see this directory's README. No field files are modified.
"""
import sys,os,struct,time,zlib,json
from pathlib import Path
import numpy as np
from routes import C,surveys
from calibrate import noise
from carriageway_pairs import candidates
from dft_clock import heavy_hours
import markings
spec=np.dtype([('key','u4'),('first','u4'),('count','u2'),('lanes','u1'),('group','u1'),
               ('flags','u2'),('stock','u1'),('maxmph','u1'),('peak','f4'),('metres','f4'),('seconds','f4'),('spacing','f4')])
gate=np.dtype([('weight','u2'),('lanes','u1'),('flags','u1'),('van','u2'),('rigid','u2'),('artic','u2'),('bus','u2'),('bike','u2'),('interval','u2')])
assert spec.itemsize==32 and gate.itemsize==16
def curves():
    d=np.load(C/'dft.npz')
    # Combine the sampled hours and a quiet shoulder/night envelope. Each
    # class integrates exactly to one daily volume. Combined C / U category.
    obs=d['hours'][[0,1,2,4]]
    result=np.zeros((4,24,7),'f8')
    result[:,7:19]=obs
    idx=[0,1,2,3,4,5,6,19,20,21,22,23]
    night=np.array([.38,.25,.18,.19,.28,.58,1.36,1.75,1.26,.95,.73,.54])
    # Heavy deliveries continue overnight. Maintain plausible mix when
    # raw subcategory totals are above AADF due to weekday sampling.
    for c in range(4):
        result[c,idx,0]=night*(1-obs[c,:,0].sum())/night.sum()
        for j in range(1,7):
            slope=night**([0,1.,1.15,.85,.63,1.35,1.17][j])
            result[c,idx,j]=slope/slope.sum()*max(.05,1-obs[c,:,j].sum())
            result[c,:,j]/=result[c,:,j].sum()
            result[c,:,j]=np.clip(result[c,:,j]/result[c,:,0],.12,4.)
    assert np.allclose(result[:,:,0].sum(1),1)
    result[:,:,0]*=24
    assert (result[:,:,0]<2.5).all()and(result>=0).all()
    return heavy_hours(result.astype('<f4'),d['counts'])
def times(r,limits):
    # Use the actual nodes for terrain-aligned paths. Speed caps follow
    # the original lane geometry, with acceleration/braking envelopes.
    # A distinct increasing origin for each route resets the prefix minima.
    p,rs=r.p,r.r
    offset=rs['first'].astype('i8')
    sizes=rs['n'].astype('i8')
    lens=rs['n']
    out=np.empty(len(p),'<f4')
    for j in range(0,len(rs),50000):
        ix=slice(j,j+50000)
        start=offset[j];block=sizes[ix]
        end=start+block.sum()
        q=p[start:end]
        kind=np.repeat(rs['kind'][ix],block)
        line=np.repeat(np.arange(len(block),dtype='i4'),block)
        s=q['s'].astype('f8')
        prev=np.r_[0.,s[:-1]]
        step=s-prev;step[s==0]=0.
        v=limits[start:end].astype('f8')
        assert np.isfinite(v).all() and v.min()>.46
        track=kind==16
        # Deflection (unit tangent chord) estimates turning radius.
        ds=np.maximum(.1,step[1:])
        ux=np.diff(q['x'])/ds;uy=np.diff(q['y'])/ds
        bend=np.hypot(np.diff(ux),np.diff(uy))
        delta=(step[1:-1]+step[2:])*.5
        turn=delta/np.maximum(.0006,bend)
        lateral=np.where(track[1:-1],1.15,2.05)
        cap=np.sqrt(turn*lateral)
        at=(step[1:-1]>0)&(step[2:]>0)&((kind[1:-1]<=8)|track[1:-1])
        v[1:-1]=np.minimum(v[1:-1],np.where(at,np.maximum(np.where(track[1:-1],8.,3.65),cap),1e3))
        # v_next² <= v² + 2 a ds. Avoid a discontinuity at tile boundaries.
        basis=5.e6*line
        ab=s*np.where(track,1.18,3.38)+basis
        v2=np.minimum.accumulate((v*v+ab)[::-1])[::-1]-ab
        ac=s*np.where(track,1.13,2.95)+basis
        v2=np.minimum.accumulate(v2-ac)+ac
        assert np.min(v2)>.15
        v=np.sqrt(v2)
        dt=2*step/(v+np.r_[1.,v[:-1]])
        integral=np.cumsum(dt)
        out[start:end]=integral-integral[offset[ix]-start][line]
        assert np.all(np.diff(out[start:end])[step[1:]>0]>0)
    assert np.isfinite(out).all()and out.min()==0.
    return out
def produce(r,s,p,urban,flow,mix,hours,road_pairs):
    a=s['index'].astype('i8')
    table=r.r
    nr=len(table)
    n=np.bincount(a,minlength=nr)
    assert (np.diff(a)>=0).all() and np.all(n>0) and n.max()<65536
    start=np.cumsum(n)-n
    mid=start+n//2
    def avg(v):return np.add.reduceat(np.asarray(v,dtype='f8'),start)/n
    def peak(v):return np.maximum.reduceat(v,start)
    def ratio(mask):return avg(np.asarray(mask,float))
    d=np.zeros(nr,spec);g=np.zeros(len(s),gate)
    d['key']=table['key'];d['first']=start;d['count']=n;d['metres']=r.length
    k=table['kind'];one=table['one']!=0
    typ=s['kind'];major=typ<=4;mot=typ<=8;trail=(typ>8)&(typ!=16);rail=typ==16
    road=k<=8;track=k==16;path=~road&~track
    assert len(flow)==mot.sum()
    ref=p['ref'];lane=p['lanes'].astype('i4')
    flag=p['flags'];extra=p['extra'];member=p['rel']
    speed=p['mph'].astype('f4')
    salt=noise(table['key']+11127)
    width=p['width']*.1
    metro=avg(urban)
    ring=(flag&64)>0
    link=(p['tag']>=16)&(p['tag']<=20)
    lc=np.take([1,3,2,2,1,1,1,1,1],np.minimum(typ,8))
    # Separate carriageways each own their left-hand lanes. Longer roads
    # use a stable lane count, with passing traffic tapering out at merges.
    count=np.where(lane>0,np.where(one[a],lane,lane//2),np.where(one[a]&~link,lc,1))
    count=np.minimum(np.clip(count,1,4),np.take([1,4,3,2,2,2,1,1,1],np.minimum(typ,8)))
    count[(width>0.)&(width<5.5)|link&(lane<=1)]=1
    count[ring]=np.minimum(2,count[ring])
    count[~mot]=1
    count,roadspacing=markings.section(s,p,one[a],count)
    lanes=np.maximum(1,(1+(ratio(count>=2)>.25).astype(int)+(ratio(count>=3)>.24).astype(int)+(ratio(count>=4)>.39).astype(int)))
    # The painted road surface, not the OSM centreline alone, sets
    # the limit. A third central turn lane is not a through lane.
    has_room=ratio(width>=11.75)>.82
    lanes=np.where(~one,np.where(has_room,np.minimum(lanes,2),1),lanes)
    lanes=np.where(one&(k>=3)&(ratio((width>0)&(width<5.5))>.22),1,lanes)
    if r.name=='Pilot':lanes=np.where((lanes>=2)&(k>1)&(table['bounds'][:,3]<24000),1,lanes)
    lanes=np.where((k==1)&one&(r.length>850)&(ratio(count>=2)>.05),np.maximum(lanes,2),lanes)
    d['lanes']=lanes;g['lanes']=count
    g['flags']=np.where(mot,((flag&1)|((flag&2))|((member&1)<<2)|((extra&4)<<1)|
                            ((ring.astype('u1'))<<4)|(link.astype('u1')<<5)|(flag&128)),0)
    # DfT publishes both directions. Split a shared road or each
    # confirmed paired carriageway evenly. Some one-way routes pass
    # both through separated sections and genuine one-way streets.
    divided=one&((k<=2)|((k<=4)&(lanes>=2)))
    urbanone=one&~divided&(k<=8)
    correction=urbanone[a]&road_pairs
    divider=np.where(urbanone[a]&~road_pairs,1.,2.)
    # Ramp counts are measured or inferred for the individual link.
    divider[one[a]&link]=1.
    divider[~one[a]&link]=2.
    paired_road=divided|(urbanone&(ratio(road_pairs)>.55))
    group=np.select([k==1,(k==2)|(k==3),k==4,road,path],[0,1,2,3,4],5)
    d['group']=group
    values=np.zeros(len(s),'f4')
    values[mot]=flow/divider[mot]/24.
    vmax=hours[:,:,0].max(1)
    rates=peak(values)
    # A saturated count still needs enough space at bends and slip roads.
    # Lane rate expressed in vehicles per hour per stream, capacity is a
    # headway limit, not a fixed graphical budget.
    cap=np.take([0,2080,1900,1670,1480,1320,1130,820,410],np.minimum(k,8))
    rates[road]=np.minimum(rates[road],lanes[road]*cap[road]/vmax[group[road]])
    d['peak'][road]=rates[road]*vmax[group[road]]
    ratios=np.minimum(1.,values/np.maximum(.01,rates[a]))
    # Short tapers through signal approaches are handled in the individual
    # lanes by the renderer. Do not lower the flow of the other lanes.
    for j,field in enumerate(['van','rigid','artic','bus','bike'],1):
        g[field][mot]=np.rint(np.clip(mix[:,j],0.,1.)*65535)
    d['flags']=(paired_road.astype(int) | ((ratio(member&1>0)>.1).astype(int)<<1)|
               ((metro>.42).astype(int)<<2) | ((ratio(ring)>.35).astype(int)<<3)|
               ((ratio(link)>.55).astype(int)<<4) | ((ratio((flag&2)>0)>.19).astype(int)<<5))
    # Lane pitch and lateral offsets stay inside the widths used to paint
    # the actual transport channel. Four-lane motorways use narrower lanes.
    d['spacing']=np.select([lanes==4,(k<=2)&(lanes>1),lanes>1,one,(k<=3),k<=5,k==8],[2.84,3.29,3.03,0.,1.67,1.48,.16],1.23)
    narrow=ratio(((lane==1)&~one[a])|((width>.2)&(width<4.3)))>.45
    d['spacing'][narrow&(lanes==1)&~one]*=.58
    default=np.take([0,70,60,56,49,43,32,22,12],np.minimum(typ,8))
    urban_speed=np.take([0,64,43,34,29,27,24,20,11],np.minimum(typ,8))
    v0=np.where(speed>0,speed,default+(urban_speed-default)*urban)
    v0=np.minimum(v0,np.take([1,70,70,70,63,61,48,32,19],np.minimum(typ,8)))
    v0[ring]=np.minimum(v0[ring],20.)
    v0[link]=np.minimum(v0[link],np.where(typ[link]==2,49.,32.))
    d['maxmph']=np.rint(avg(v0))
    actual=np.clip(v0*.44704*(.84+.123*salt[a])*(1-.065*urban),2.65,32.2)
    # Paths remain quiet off-network. National long distance trails,
    # signed footpaths, urban pavements, cycle routes and popular hills
    # each have different typical rates, paces and party sizes.
    hiking=(member&4)>0;national=(member&64)>0;pub=(flag&8)>0
    side=(extra&2)>0;rough=(flag&32)>0
    hub=np.zeros(len(p),'f4')
    # Influence of mapped visitor centres/summits, on surveyed paths only.
    for x,y,km,mult in [(260100,354300,4,20),(321200,510500,3.3,10),(321000,504500,5,13),
                        (216650,771300,4.3,14),(298900,804500,5,7),(340600,292400,3.5,5),
                        (355000,390000,3.6,5),(449950,75250,3.5,5),(432000,85000,6,8),
                        (396000,82000,3.5,9),(405500,83000,2.6,12),(381100,79800,3.1,11),
                        (314200,217000,4.7,15),(324000,237000,3.8,7),(496000,212400,3.5,7),
                        (526000,111100,3.5,5),(553300,96000,5,10),(221700,656300,5,8),
                        (451500,482500,4,6),(413000,383000,5.5,9),(415800,335000,3.7,7),
                        (490800,111600,3.4,5),(371500,439800,4.3,9),(350100,467700,4,7)]:
        dx=(s['x']-x)/(km*1000);dy=(s['y']-y)/(km*1000)
        z=dx*dx+dy*dy
        hub=np.maximum(hub,np.maximum(0.,1.-z*.54)**2*mult)
    cyclist=typ==11
    rider=typ==14
    weight=.78+salt[a]*.47
    frequency=np.select([cyclist,rider,typ==9,typ==10],[4.7+22*urban+19*(member&8>0)+13*national,
                       1.43+2.25*urban,.66+1.5*urban,7.1+37*urban],1.11+5.2*urban)
    frequency+=(~cyclist)*(.92*pub+3.1*hiking+3.1*national+2.6*side*urban+hub)
    frequency[(flag&4>0)&~cyclist&~rider]=0.
    frequency[(extra&8>0)&cyclist]=0.
    frequency[rider&(extra&16>0)]=0.
    frequency[~trail]=0.
    # Smaller parties in villages and off the hill paths.
    rates=peak(frequency*weight)
    d['peak'][path]=rates[path]
    ratios[trail]=(frequency[trail]*weight[trail])/np.maximum(.01,rates[a[trail]])
    g['flags'][trail]=(pub.astype('u1')|((rough.astype('u1'))<<1)|((hiking.astype('u1'))<<2)|
        ((national.astype('u1'))<<3)|((side.astype('u1'))<<4)|(((urban>.38).astype('u1'))<<5)|
        (((hub>2).astype('u1'))<<6)|(((member&16>0).astype('u1'))<<7))[trail]
    gait=np.where(cyclist,4.1+2.5*salt[a],np.where(rider,1.32+.53*salt[a],1.05+.47*salt[a]))
    actual[trail]=(gait*(1.-.15*rough))[trail]
    d['flags'][path]=((ratio((g['flags']&78)>0)>.22).astype(int) | ((metro>.4).astype(int)<<2))[path]
    # Main lines, intercity, local diesel, electrics, freight, trams and
    # heritage services. Service frequency is illustrative, not a timetable.
    rails=flag
    lines=(member&2)>0
    express=(member&32>0)|(rails&128>0)|(speed>99)
    freight=(rails&8)>0
    electric=rails&32>0
    preserved=(rails&16>0)|(member&128>0)|(p['tag']==35)
    tram=(p['tag']==33)|(p['tag']==34)
    siding=rails&1>0
    main=rails&2>0
    inter=ratio(express)>.31
    metroline=ratio(tram)>.3;heritage=ratio(preserved)>.25
    passenger=ratio(lines)>.11
    cargo=(ratio(freight)>.15)|(~passenger&~heritage&~metroline)
    wire=ratio(electric)>.45
    stop=ratio(siding)>.57
    stock=np.select([heritage,metroline,cargo,inter,wire],[6,5,4,3,2],1)
    d['stock'][track]=stock[track]
    base_rate=np.select([heritage,metroline,cargo,inter,wire,ratio(main)>.5],
                 [1.22,7.5+14.5*metro,1.13,6.9+6.6*metro,5.4+7.6*metro,3.45+3.65*metro],1.42+2.8*metro)
    # v preference follows the source orientation. 'pair' convention is
    # 1 if an opposite track to our right suggests forward running.
    vote=np.where((extra&6)!=0,2.*np.where((extra&2)>0,1,-1)*np.where(p['reverse'],-1,1),
                np.where(p['pair']==1,1.,np.where(p['pair']==2,-1.,0.)))
    bias=avg(vote);paired=np.abs(bias)>.22
    d['flags'][track]=((paired.astype(int)|((bias<0.).astype(int)<<1)|(wire.astype(int)<<2)|
        ((ratio(rails&64>0)>.37).astype(int)<<3)|((ratio(main)>.3).astype(int)<<4)|
        ((ratio(p['tag']==35)>.44).astype(int)<<5)|((metro>.41).astype(int)<<6)))[track]
    # The Llanberis rack railway runs southeast towards the summit.
    # Use the actual rack tag, rather than the proximity of this railway
    # to busy narrow gauge services through the same mountains.
    small=track&heritage&((d['flags']&32)>0)
    widths=np.load(C/'gauges.npy')
    narrow=(p['tag']==35)&rail
    ways=p['way'][narrow]
    matches=widths[np.searchsorted(widths[:,0],ways)]
    assert np.array_equal(matches[:,0],ways)
    gauge=np.zeros(len(s),dtype='u1')
    gauge[narrow]=np.select([matches[:,1]<=280,matches[:,1]<=351,matches[:,1]<=410,
                   matches[:,1]<=625,matches[:,1]<=698,matches[:,2]>0],[1,2,3,4,5,7],6)
    gauge_code=peak(gauge)
    d['flags'][small]|=gauge_code[small].astype('u2')<<9
    rack=small&(gauge_code==7)
    uphill=s['y'][start]>s['y'][start+n-1]
    if np.any(rack):assert np.count_nonzero(rack)==1 and 7150<r.length[rack][0]<8250
    d['flags'][rack]|=128
    d['flags'][rack&uphill]|=256
    print(r.name,'narrow gauge',np.count_nonzero(small),'rack',d['key'][rack],flush=True)
    d['peak'][track]=np.where(stop,0.,base_rate*(.92+.21*salt))[track]
    ratios[rail]=np.where(siding,.3,1.)[rail]
    v0=np.where(speed>0,speed,np.where(main,83,54))
    d['maxmph'][track]=np.clip(avg(v0),5,190)[track]
    actual[rail]=(np.clip(np.minimum(v0,np.take([0,81,98,132,63,44,25],stock[a]))*.44704*(.79+.12*salt[a]),3.,60.))[rail]
    actual[small[a]]=np.minimum(actual[small[a]],6.89)
    # ~8km/h in service after the consist pace is applied. Steam and
    # diesel share the same line and alternating direction schedule.
    actual[rack[a]]=2.436
    d['maxmph'][rack]=5
    g['weight']=np.rint(np.clip(ratios,0.,1.)*65535)
    g['interval']=np.rint(actual*100.)
    g['interval'][mot]=np.rint(1000.*roadspacing[mot])
    # Original node order and cumulative distances are preserved. Replace
    # only the time axis, for direct seeking and deterministic reverse play.
    assert np.isfinite(d['peak']).all()and d['peak'].max()<12000.
    limits=np.empty(len(r.p),'f4')
    for begin in range(0,nr,40000):
        end=min(begin+40000,nr)
        j=np.repeat(np.arange(begin,end),table['n'][begin:end].astype('i8'))
        lo=table['first'][begin];hi=lo+len(j)
        u=np.minimum(n[j]-1,(r.p['s'][lo:hi]*n[j]/r.length[j]).astype('i8'))
        limits[lo:hi]=actual[start[j]+u]
    seconds=times(r,limits)
    d['seconds']=seconds[r.index]
    # Single-track alternations leave space for the whole train to clear.
    single=track&~paired
    # Even a slow freight must clear the end of a single line before an
    # opposing train departs. Include the tail and both slots' jitter.
    v_exit=np.minimum(actual[start],actual[start+n-1])
    rear=np.where(rack,12.,np.where(heritage,96.,np.where(metroline,23.,254.)))
    clear=(d['seconds']+rear/np.maximum(.5,v_exit))/np.where(heritage|metroline,.89,.76)
    d['peak'][single]=np.minimum(d['peak'][single],.972*3600./(clear[single]+24.))
    assert d['seconds'].min()>0 and (d['peak']>=0).all()
    print(r.name,'active routes',np.count_nonzero(d['peak']),'rail stock',
        np.bincount(d['stock'][track&(d['peak']>0)],minlength=7),'paired',paired[track].sum(),
        'top',d['peak'].max(),'hours',np.round(seconds[r.index].sum(dtype='f8')/3600.),flush=True)
    return d,g,seconds,markings.record(s,p,one[a],count,gauge),int(np.count_nonzero(correction))

def bake(root,outer,out):
    s=np.load(C/'sites.npy',mmap_mode='r')
    p=np.load(C/'match.npy',mmap_mode='r')
    m=np.load(C/'urban.npy',mmap_mode='r')
    z=np.load(C/'flow.npz')
    flow=z['volume'];mix=z['shares']
    hours=curves()
    begin=time.time()
    r=surveys(root,outer);nr=[];npnt=[];ns=[]
    paired=candidates(r,s,p)
    print('Paired signed road samples',int(np.count_nonzero(paired)),flush=True)
    paired[s['kind']<=8]|=z['minor_pairs']
    print('Paired local road samples',int(np.count_nonzero(z['minor_pairs'])),flush=True)
    tmp=out.with_suffix('.work')
    assert out.parent.is_dir()
    i=0;stats={};crc=0;records=[]
    with tmp.open('wb')as f:
        f.write(bytes(48))
        def write(data):
            nonlocal crc
            data=np.ascontiguousarray(data)
            crc=zlib.crc32(data,crc)
            data.tofile(f)
        write(hours)
        for j,route in enumerate(r):
            start,end=np.searchsorted(s['area'],[j,j+1])
            sl=slice(start,end)
            count=np.count_nonzero(s['kind'][sl]<=8)
            d,g,sec,roads,corrected=produce(route,s[sl],p[sl],m[sl],flow[i:i+count],mix[i:i+count],hours,paired[sl])
            records.append(roads)
            i+=count
            nr.append(len(d));npnt.append(len(sec));ns.append(len(g))
            write(d);write(g);write(sec)
            stats[route.name]=dict(records=len(d),gates=len(g),nodes=len(sec),pairedCorrectionGates=corrected,
             active=[int(np.sum((route.r['kind']==k)&(d['peak']>0))) for k in range(17)],
             stock=[int(np.sum((d['stock']==k)&(d['peak']>0)))for k in range(1,7)])
            print('elapsed',round(time.time()-begin,2),flush=True)
        assert i==len(flow)
        size=f.tell()
        f.seek(0)
        f.write(struct.pack('<8s10I',b'OSFLOW02',*nr,*npnt,*ns,crc))
    assert size==48+hours.nbytes+sum(nr)*32+sum(ns)*16+sum(npnt)*4
    markings.store(out.parent/'Carriageways.bin',records)
    tmp.replace(out)
    stats.update(crc=crc,bytes=size)
    (out.parent/'compiled.json').write_text(json.dumps(stats))
    print('bytes',size,'route counts',nr,'samples',ns,'path vertices',npnt,'CRC',crc,flush=True)
if __name__=='__main__':bake(sys.argv[1],sys.argv[2],Path(sys.argv[3]))
