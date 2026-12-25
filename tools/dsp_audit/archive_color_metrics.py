"""Analyze archive_color_space.cpp output; source vocals stay private.
Broad spectral envelope proxy, not direct formant measurements or a listening score.
"""
import argparse, json, pathlib
import numpy as np
from scipy.signal import welch
from scipy.ndimage import gaussian_filter1d
from scipy.io.wavfile import write

def db(x): return 20*np.log10(np.maximum(x,1e-15))
def curve(x):
    f,p=welch(x,48000,nperseg=2048,noverlap=1536)
    g=np.geomspace(300,7000,128)
    y=10*np.log10(np.maximum(np.interp(g,f,p),1e-14))
    y=gaussian_filter1d(y,3)
    return y-y.mean()
def rms(x): return np.sqrt(np.mean(np.square(x,dtype=np.float64)))
def main():
    p=argparse.ArgumentParser();p.add_argument('tones');p.add_argument('sources',nargs='+');p.add_argument('--out',required=True);p.add_argument('--audio');a=p.parse_args()
    rows=np.array([[float(v) for v in line.strip().split(',')[1:]] for line in open(a.tones) if line.startswith('tone,')]); res={'tone_count':len(rows),'exciter':{}}
    for k,name in enumerate(['compact_97','full_257']):
        alias=(rows[:,3]==1)&(rows[:,7]>-100);desired=(rows[:,3]==0)&(rows[:,7]>-100)
        delta=rows[:,8+k]-rows[:,7]
        res['exciter'][name]={'latency_samples':24 if k==0 else 64,'alias_cases':int(alias.sum()),'median_alias_reduction_db':float(np.median(-delta[alias])),'worst_alias_reduction_db':float(np.min(-delta[alias])),'max_fundamental_error_db':float(np.max(np.abs(rows[:,5+k]-rows[:,4]))),'desired_harmonic_cases':int(desired.sum()),'max_desired_harmonic_error_db':float(np.max(np.abs(delta[desired])))}
    res['sources']={}; aud=pathlib.Path(a.audio) if a.audio else None
    for name in a.sources:
        src=pathlib.Path(name);x=np.fromfile(src,dtype='<f4');z=np.fromfile(str(src)+'.candidates',dtype='<f4').reshape(-1,11);c=curve(x[4800:-4800]);s={}
        for k,n in enumerate(['base','gradient','envelope','gentle_gradient']):
            y=z[4800:-4800,2*k:2*k+2];s[n]={'envelope_rmse_db':[float(np.sqrt(np.mean((curve(y[:,i])-c)**2))) for i in range(2)],'peak_dbfs':float(db(np.abs(y).max()))}
        for k,n in enumerate(['compact_97','full_257']):
            d=24 if k==0 else 64;ref=z[4800:-4800-d,8];y=z[4800+d:-4800,9+k];s[n]={'aligned_residual_db':float(db(rms(ref-y)/rms(ref))),'peak_dbfs':float(db(np.abs(y).max()))}
        res['sources'][src.stem]=s
        if aud:
            # Same-take level matched, common attenuation. Deterministic labels
            # intentionally hide algorithm names in file names; key in report.
            dest=aud/src.stem;dest.mkdir(parents=True,exist_ok=True)
            for family,signals in [('doubler',[z[:,0:2],z[:,6:8],z[:,2:4],z[:,4:6]]),('exciter',[z[:-64,8],z[24:-40,9],z[64:,10]])]:
                n=min(map(len,signals));signals=[y[:n].astype(np.float64) for y in signals]; target=min(rms(y) for y in signals);scaled=[y*(target/max(rms(y),1e-12)) for y in signals];safe=min(1,.89/max(np.max(np.abs(y)) for y in scaled))
                for i,y in enumerate(scaled):write(dest/f'{family}_{chr(65+i)}.wav',48000,(y*safe).astype(np.float32))
    pathlib.Path(a.out).write_text(json.dumps(res,indent=2));print(json.dumps(res,indent=2))
if __name__=='__main__':main()
