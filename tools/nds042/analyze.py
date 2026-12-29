"""Attribute matched generic host frame tails; never promote on these profiles."""
import math,re,statistics
from pathlib import Path
def need(ok,msg):
    if not ok:raise ValueError(msg)
def mean(xs):return statistics.mean(xs) if xs else None
def pct(xs,q):return sorted(xs)[math.ceil(len(xs)*q)-1] if xs else None
def read_trace(log,old,cap=960):
    lines=Path(log).read_text().splitlines()
    meta=[re.fullmatch(r'\[nds042-meta\] frames=(\d+) workers=(\d+) overflow=(\d+)',x) for x in lines if x.startswith('[nds042-meta]')]
    need(len(meta)==1 and meta[0] and int(meta[0][1])==cap and int(meta[0][3])==0,'Incomplete 042 capture')
    fs=[list(map(int,x.split()[1:])) for x in lines if x.startswith('[nds042-frame] ')]
    ws=[list(map(int,x.split()[1:])) for x in lines if x.startswith('[nds042-worker] ')]
    need(len(fs)==cap and len(ws)==int(meta[0][2]) and len(ws)>=cap-2,'Dropped frame/worker capture')
    need(len(old)==cap,'Missing 040 frames')
    workers=[]
    for i,w in enumerate(ws,1):
        need(len(w)==6 and w[0]==i and w[5]==1 and 0<=w[3]<=w[2]-w[1]+50000 and w[4] in (0,1),'Invalid worker span')
        need(not workers or w[1]>=workers[-1][2],'Overlapping worker spans')
        workers.append(w)
    metrics=[]
    for i,row in enumerate(fs,1):
        need(len(row)==14 and row[0]==i and row[4]==1,'Invalid frame record')
        _,a,b,cpu,valid,*buckets=row
        wall=b-a
        need(wall>=0 and 0<=cpu<=wall+50000,'Invalid main core span')
        need(abs(wall-old[i-1][0]*1000)<500000,'Mismatched 040/042 core scope')
        need(i==1 or a>=fs[i-2][2],'Overlapping core frames')
        line,barrier,drain=[buckets[n:n+3] for n in (0,3,6)]
        for w,c,n in (line,barrier,drain):
            need(0<=c<=w+50000 and n>=0,'Invalid wait span')
        need(sum(x[0] for x in (line,barrier,drain))<=wall+50000,'Overlapping waits')
        lc,bc,dc=[max(0,w-c) for w,c,_ in (line,barrier,drain)]
        off=wall-cpu
        residual=off-lc-bc-dc
        need(residual>=-50000,'Unreconciled wait accounting')
        overlap=sum(max(0,min(b,w[2])-max(a,w[1])) for w in workers)
        metrics.append(dict(index=i,wall=wall/1e6,cpu=cpu/1e6,off_cpu=off/1e6,line_off_cpu=lc/1e6,
                            barrier_off_cpu=bc/1e6,drain_off_cpu=dc/1e6,other_off_cpu=residual/1e6,
                            worker_overlap_wall=overlap/1e6,line_calls=line[2],barrier_calls=barrier[2],drain_calls=drain[2]))
    return metrics,workers
FIELDS=('wall','cpu','off_cpu','line_off_cpu','barrier_off_cpu','drain_off_cpu','other_off_cpu','worker_overlap_wall')
def summary(rs):
    return {'n':len(rs),'mean':{k:mean([r[k] for r in rs]) for k in FIELDS},
            'p95':{k:pct([r[k] for r in rs],.95) for k in FIELDS},
            'calls':{k:sum(r[k] for r in rs) for k in ('line_calls','barrier_calls','drain_calls')}}
def analyze(metrics,workers):
    heavy=metrics[269:690]
    # Thresholds derived from observed 041 shoulders; these are diagnostic
    # cohorts, not revised 041 acceptance criteria. Keep intermediate frames.
    normal=[r for r in heavy if r['wall']<7]
    slow=[r for r in heavy if r['wall']>=8]
    middle=[r for r in heavy if 7<=r['wall']<8]
    base,a=summary(normal),summary(slow)
    excess=None
    if len(normal)>=20 and len(slow)>=20:
        excess={k:a['mean'][k]-base['mean'][k] for k in FIELDS}
    render=[(r[2]-r[1])/1e6 for r in workers if not r[4]]
    render_cpu=[r[3]/1e6 for r in workers if not r[4]]
    return {'heavy':summary(heavy),'under7':base,'7to8':summary(middle),'at_least8':a,'slow_minus_normal_mean_ms':excess,
            'worker_spans_all_phases':{'renders':len(render),'identical':len(workers)-len(render),'wall_p95_ms':pct(render,.95),'cpu_p95_ms':pct(render_cpu,.95)}}
