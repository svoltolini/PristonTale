"""Inspect matched stereo blocks and viewport dumps, then encode them with a local FFmpeg.
Usage: python3 Scripts/vfx_clips.py --ffmpeg /path/to/ffmpeg --out /new/review/clips /path/to/run ...
"""
import argparse, subprocess as sp, json, re, struct, math, array
from pathlib import Path
ap=argparse.ArgumentParser()
ap.add_argument('--ffmpeg',default='ffmpeg')
ap.add_argument('--out',required=True,type=Path)
ap.add_argument('runs',nargs='+',type=Path)
args=ap.parse_args()
args.out.mkdir(parents=True,exist_ok=True)
for run in args.runs:
    meta=json.loads((run/'result.json').read_text())
    if not meta['ok']:continue
    log=(run/'run.log').read_text(errors='replace')
    flags=(run/'args').read_text()
    rate=int((re.findall(r'-FPS=(\d+)',flags) or ['30'])[0])
    size=meta['size']
    W,H=map(int,size.split('x'))
    samples=24000//rate
    for video in run.glob('*.bgra'):
        audio=video.with_suffix('.pcm')
        slug=run.name+'-'+video.stem
        n,extra=divmod(video.stat().st_size,W*H*4)
        assert n and extra==0 and audio.exists(),slug
        count=audio.stat().st_size//4
        assert count==n*samples and audio.stat().st_size==count*4,(slug,n,count,n*samples)
        if video.stem=='PristonFX':assert f'FX_FILM closed=1 frames={n} requested={n}' in log,slug
        with audio.open('rb') as f:
            peak,silence,rms=0,0,[]
            for j in range(n):
                block=array.array('h',f.read(samples*4))
                peak=max(peak,max(block),-min(block))
                power=sum(x*x for x in block)/len(block)
                silence+=int(power==0)
                rms.append(round(10*math.log10(max(power,1)/32768**2),2))
        assert peak>0 and silence<n
        cuts=[(int(frame),scene) for frame,scene in re.findall(r'FX_CUT frame=(\d+) scene=(\w+)',log)]
        # Use boundaries logged by the game, including the early end of a solo scene.
        if not cuts and video.stem=='PristonPlayers':
            looks=['Mage','Knight','Archer','Cleric','Orc','Berserker']
            frames=re.findall(r'PLAYER_FRAME (\d+) (\d+) ',log)
            if any(k=='6' for k,_ in frames):  # Archived seven-look recording
                looks[0]='Sunwell Mage'
                looks.append('Court Mage')
            if len(frames)==n:cuts=[(i,looks[int(k)]) for i,(k,j) in enumerate(frames) if j=='0' and int(k)<len(looks)]
        elif not cuts and video.stem=='Starfall' and n==384 and 'wardens frame=315' in log:
            cuts=[(0,'Approach'),(92,'First cast'),(192,'Second cast'),(292,'Final cast')]
        elif not cuts:
            ends=list(map(int,re.findall(r'PristonTour combat scene=[^\n]+frames=(\d+)',log)))
            titles={'CloverKnave':['First encounter','Second encounter'],'MageHunt':['Solo','Three','Four','Five'],
                'BellThief':['Bell Thief'],'WindbellCast':['Clover Knave','Orchard Guard','Thornshot','Briar Watch',
                'Reed Hexer','Brook Seer','Scale Warden','Bellscar Orc','Vale Wyrm']}.get(video.stem)
            if titles and len(ends)==len(titles) and ends[-1]==n:cuts=list(zip([0]+ends[:-1],titles))
        main=args.out/(slug+'.mp4')
        info=dict(source=str(run.resolve()),video=video.name,frames=n,size=size,fps=rate,seconds=round(n/rate,3),
                  samples=count,hz=24000,peak=peak,silentFrames=silence,sections=cuts,rms_dBFS=rms)
        print(slug,n,rate,peak,silence,cuts,flush=True)
        if main.exists():
            prior=json.loads(main.with_suffix('.json').read_text())
            if prior['source']!=info['source'] or prior['frames']!=n:raise RuntimeError('Use a fresh destination for '+slug)
        info['sync']=[dict(frame=int(f),cue=int(c),kind=int(k),side=int(s),wet=float(w)) for f,c,k,s,w in
                      re.findall(r'FX_SYNC frame=(\d+) cue=(\d+) kind=(-?\d+) side=(\d+) wet=([.\d]+)',log)]
        if not main.exists():
            part=args.out/(slug+'.part.mp4')
            sp.run([args.ffmpeg,'-y','-v','error','-f','rawvideo','-pixel_format','bgra','-video_size',size,
                '-framerate',str(rate),'-i',video,'-f','s16le','-ar','24000','-ac','2','-i',audio,
                '-c:v','libx264','-threads','4','-crf','16','-preset','veryfast','-pix_fmt','yuv420p',
                '-c:a','aac','-b:a','144k','-movflags','+faststart',part],check=True)
            check=sp.run([args.ffmpeg,'-v','error','-i',part,'-map','0:v','-map','0:a','-f','null','-','-progress','pipe:1'],capture_output=True,check=True)
            assert int(re.findall(rb'frame=(\d+)',check.stdout)[-1])==n and not check.stderr,slug
            part.rename(main)
        main.with_suffix('.json').write_text(json.dumps(info,indent=2))
