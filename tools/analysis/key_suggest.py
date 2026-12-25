#!/usr/bin/env python3
"""Offline SkellKey suggestion; no automatic tuning or plugin dependency.
Requires numpy and soundfile. Returns ambiguity rather than claiming certainty.
"""
import argparse
import json
import numpy as np

NAMES = 'C C# D D# E F F# G G# A A# B'.split()
MAJOR = np.array([6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88])
MINOR = np.array([6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17])

def suggest(audio, sr):
    audio=np.asarray(audio,dtype=np.float64)
    if audio.ndim==1: audio=audio[:,None]
    if sr<8000 or audio.ndim!=2 or not np.isfinite(audio).all(): raise ValueError('invalid audio')
    n=1<<int(np.ceil(np.log2(sr*.5))); hop=n//2
    f=np.fft.rfftfreq(n,1/sr); lo=np.searchsorted(f,55); hi=np.searchsorted(f,min(2200,sr*.45))
    chroma=np.zeros(12); frames=0; window=np.hanning(n)
    for start in range(0,len(audio)-n+1,hop):
        x=audio[start:start+n]; rms=np.sqrt(np.mean(x*x))
        if rms<1e-5: continue
        mag=np.sqrt(np.mean(np.abs(np.fft.rfft(x*window[:,None],axis=0))**2,axis=1))
        ids=np.arange(max(1,lo),min(hi,len(mag)-1)); ids=ids[(mag[ids]>mag[ids-1])&(mag[ids]>=mag[ids+1])]
        ids=ids[mag[ids] > max(mag.max()*.025,1e-12)]
        if not len(ids): continue
        a,b,c=np.log(np.maximum(mag[ids-1],1e-15)),np.log(np.maximum(mag[ids],1e-15)),np.log(np.maximum(mag[ids+1],1e-15))
        delta=np.clip(.5*(a-c)/np.minimum(a-2*b+c,-1e-12),-.5,.5)
        hz=(ids+delta)*sr/n; midi=69+12*np.log2(hz/440); notes=np.rint(midi).astype(int)%12
        weights=mag[ids]**.7*np.exp(-3*(midi-np.rint(midi))**2)
        frame=np.bincount(notes,weights=weights,minlength=12); chroma+=frame/max(frame.sum(),1e-15);frames+=1
    if frames<4 or chroma.sum()==0: return {'status':'insufficient_audio','candidates':[]}
    chroma/=chroma.sum(); centered=chroma-chroma.mean(); norm=np.linalg.norm(centered)
    if norm<1e-8 or np.count_nonzero(chroma>.045)<4: return {'status':'insufficient_pitch_variety','candidates':[]}
    scores=[]
    for mode,profile in [('major',MAJOR),('minor',MINOR)]:
        for root in range(12):
            p=np.roll(profile,root);p=p-p.mean();score=float(np.dot(centered,p)/(norm*np.linalg.norm(p)))
            scores.append({'key':NAMES[root],'scale':mode,'root':root,'score':round(score,6)})
    scores.sort(key=lambda x:-x['score']); margin=scores[0]['score']-scores[1]['score']
    return {'status':'suggestion' if margin>=.05 and scores[0]['score']>=.5 else 'ambiguous','margin':round(margin,6),'frames':frames,'candidates':scores[:3]}

if __name__=='__main__':
    import soundfile as sf
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('audio');args=p.parse_args();x,sr=sf.read(args.audio,always_2d=True);print(json.dumps(suggest(x,sr),indent=2))
