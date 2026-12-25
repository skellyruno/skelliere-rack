import numpy as np
from key_suggest import suggest
sr=24000
for mode,progression in [('major',[(0,4,7),(5,9,0),(7,11,2),(0,4,7)]),('minor',[(0,3,7),(5,8,0),(7,11,2),(0,3,7)])]:
    for root in range(12):
        t=np.arange(sr*2)/sr
        x=np.concatenate([sum(.1*np.sin(2*np.pi*440*2**((48+root+i-69)/12)*t) for i in chord) for chord in progression]);r=suggest(x,sr)
        assert r['candidates'] and r['candidates'][0]['root']==root and r['candidates'][0]['scale']==mode,(mode,root,r)
        print(mode,root,r['status'],r['margin'])
assert suggest(np.zeros(sr*3),sr)['status']=='insufficient_audio'
assert suggest(np.sin(2*np.pi*440*np.arange(sr*4)/sr),sr)['status']=='insufficient_pitch_variety'
print('24 synthetic progressions; silence and single note abstention passed')
