#!/usr/bin/env python3
"""Worker/main critical path attribution for 041 HOLD. No title data or APK."""
import argparse,json,os,pathlib,shutil,statistics,sys
D=pathlib.Path(__file__).resolve().parent
sys.path.insert(0,str(D.parent/"nds041"))
import evaluate as e
from overlay import apply
from analyze import read_trace,analyze
def main():
    p=argparse.ArgumentParser();p.add_argument('--archive',type=pathlib.Path,required=True);p.add_argument('--fixture',type=pathlib.Path,required=True)
    p.add_argument('--work',type=pathlib.Path,required=True);p.add_argument('--report',type=pathlib.Path,required=True);a=p.parse_args()
    work=a.work.resolve();report=a.report.resolve();work.mkdir();report.mkdir()
    fixture=a.fixture.resolve(strict=True)
    e.check(e.sha(fixture)=="ea0f91e06f14482a2bc5a677fb9857d188663f20b35ffcae7fdc27dc211395d8","Not exact 041 fixture")
    binaries,sdl,build=e.build(a.archive.resolve(),work,overlay=apply)
    (report/'BUILD.json').write_text(json.dumps(build,indent=2)+'\n')
    shutil.copy2(work/'pair/PAIR.json',report/'PAIR.json')
    baseline={};runs=[]
    output={'stage':'042','purpose':'Attribution only after 041 HOLD; not a promotion screen or Android result','prior_run':52419789610,
            'fixture_sha256':e.sha(fixture),'build':build,'observer_off':baseline,'profiled':runs}
    os.environ['NDS_ATTR042']='0'
    for v in ('control','candidate'):
        folder=work/f'off-{v}';baseline[v]=e.interactive(binaries[v],fixture,folder,sdl,True)
        log=folder/'runtime.log';e.check('[nds042-meta]' not in log.read_text(),'Disabled diagnostic emitted trace')
        shutil.copy2(log,report/f'off-{v}.log')
    e.check(baseline['control']['frame_fnv']==baseline['candidate']['frame_fnv']=="a3deae94f63706af,6dad8dc766280383",'041 final image changed')
    e.check(baseline['control']['callback_frames']==baseline['candidate']['callback_frames']==1024,'Different 041 audio callback quantum')
    os.environ['NDS_ATTR042']='1'
    for i,order in enumerate((('control','candidate'),('candidate','control')),1):
        row={}
        for v in order:
            folder=work/f'profile{i}-{v}';r=e.interactive(binaries[v],fixture,folder,sdl,True)
            e.check(r['frame_fnv']==baseline[v]['frame_fnv'],'Observed frame hash changed')
            e.check(r['callback_frames']==baseline[v]['callback_frames'],'Observed audio callback quantum changed')
            log=folder/'runtime.log';shutil.copy2(log,report/f'profile{i}-{v}.log')
            _,w,_=e.parse(log);samples=[s for x in w for s in x['samples']]
            frames,workers=read_trace(log,samples,e.CAP)
            metrics=analyze(frames,workers)
            row[v]={'summary_040':r,'attribution':metrics,
                    'vs_observer_off_heavy_median_ms':r['phases']['heavy']['core_median_ms']-baseline[v]['phases']['heavy']['core_median_ms'],
                    'vs_observer_off_heavy_p95_ms':r['phases']['heavy']['core_p95_ms']-baseline[v]['phases']['heavy']['core_p95_ms']}
        runs.append(row)
        (report/'ATTRIBUTION.json').write_text(json.dumps(output,indent=2)+'\n')
        print('042 pair',i,json.dumps(row),flush=True)
    output['decision']='DIAGNOSTIC_ONLY_041_HOLD_REMAINS'
    (report/'ATTRIBUTION.json').write_text(json.dumps(output,indent=2)+'\n')
if __name__=='__main__':main()
