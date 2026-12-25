import sys
import unittest
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from measure_recording_trim import estimate

class ReferenceTrim(unittest.TestCase):
    def setUp(self):
        self.rate=48000
        t=np.arange(2*self.rate)/self.rate
        x=.12*(.6+.4*np.sin(2*np.pi*3*t))*np.sin(2*np.pi*197*t)
        self.ref=np.column_stack((x,.7*x))

    def test_known_gain(self):
        for db in (-12,-6,-7.35,0,6,12,24):
            x=self.ref*10**(db/20)
            if np.max(np.abs(x))>=1: continue
            r=estimate(self.ref,x,self.rate)
            self.assertAlmostEqual(r['measured_db'],-db,places=9)
            self.assertLessEqual(abs(r['predicted_level_error_db']),.050000001)

    def test_quiet_at_source(self):
        ref=self.ref*.1
        self.assertEqual(estimate(ref,ref,self.rate)['input_knob_db'],0)

    def test_pcm_quantization(self):
        x=np.round(self.ref*10**(-12/20)*32768)/32768
        self.assertEqual(estimate(self.ref,x,self.rate)['input_knob_db'],12)

    def test_reject_not_gain_only(self):
        ref=self.ref
        bad=[np.roll(ref,37,axis=0),-ref,ref[:,::-1],ref*np.linspace(.4,.8,len(ref))[:,None],
             np.clip(ref*20,-1,1),np.zeros_like(ref),ref[:-1],ref*np.nan,ref*.1]
        for x in bad:
            with self.subTest(shape=x.shape):
                with self.assertRaises(ValueError):estimate(ref,x,self.rate)

if __name__=='__main__':unittest.main()
