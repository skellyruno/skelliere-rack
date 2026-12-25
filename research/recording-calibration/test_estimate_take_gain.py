import unittest
import numpy as np
from estimate_take_gain import estimate_take_gain

class FixedTake(unittest.TestCase):
    def test_bounds_and_scale(self):
        for sr in (32000,44100,48000,88200,96000,192000):
            t=np.arange(sr*2)/sr
            a=.13*np.sin(2*np.pi*180*t)
            x=np.column_stack((a,a*.6))
            r=estimate_take_gain(x,sr)
            self.assertGreater(r['input_knob_db'],0)
            b=estimate_take_gain(x*.5,sr)
            self.assertLessEqual(b['input_knob_db'],12)
            self.assertAlmostEqual(b['continuous_gain_db'],min(12,r['continuous_gain_db']+20*np.log10(2)),places=8)
            self.assertLessEqual(r['predicted_sample_peak_dbfs'],-1)
    def test_peak_cap_and_hot_take(self):
        x=np.full((48000,2),.02); x[-1,1]=.8
        r=estimate_take_gain(x,48000)
        self.assertLessEqual(r['input_knob_db'],.9)
        self.assertLessEqual(r['predicted_sample_peak_dbfs'],-1)
        x[-1,1]=.99
        self.assertEqual(estimate_take_gain(x,48000)['input_knob_db'],0)
    def test_reject(self):
        for x in (np.zeros((48000,2)),np.ones((48000,2)),np.full((48000,2),np.nan),np.zeros((100,2)),np.zeros((48000,3))):
            with self.assertRaises(ValueError):estimate_take_gain(x,48000)
    def test_fixed_gain_preserves_stereo(self):
        x=np.tile(np.array([.03,.06]),(48000,1));g=10**(estimate_take_gain(x,48000)['input_knob_db']/20)
        np.testing.assert_allclose((x*g)[:,1]/(x*g)[:,0],2.)

if __name__=='__main__':unittest.main()
