import unittest
from rt_audit_summary import summary

def fixture(mode='paced',win=False):
    # budget=1 ms; 2nd callback woke late, 3rd processing itself missed.
    return [dict(mode=mode,workload='rack',rate='128000',block='128',instances='2',monitor='1',qpc_frequency='10000000' if win else '-1',device_xruns_before='-1',device_xruns_after='-1',index=str(i),frames='128',finite='1',start_ns=str(s),scheduled_ns=str(i*1000000) if mode=='paced' else '-1',wall_ns=str(w),dsp_ns=str(w-100),cpu_ns=str(c),thread_cycles='5000' if win else '-1',thread_id='1') for i,(s,w,c) in enumerate([(0,400000,300000),(1600000,500000,400000),(2200000,1100000,1000001)])]
class AuditTests(unittest.TestCase):
    def test_distinguish_wake_and_work(self):
        s=summary(fixture(),3);self.assertEqual(s['processing_misses'],1);self.assertEqual(s['scheduled_deadline_misses'],2);self.assertEqual(s['cpu_misses'],1)
    def test_windows_no_false_cpu_classification(self):
        s=summary(fixture(win=True),3);self.assertIsNone(s['cpu_misses']);self.assertEqual(s['cycles_p99'],5000)
    def test_incomplete(self):
        with self.assertRaises(ValueError):summary(fixture(),4)
    def test_bad_row(self):
        r=fixture();r[1]['finite']='0'
        with self.assertRaises(ValueError):summary(r,3)
    def test_device_counter_unknown(self):
        s=summary(fixture('device'),3);self.assertIsNone(s['device_xrun_delta']);self.assertIsNone(s['scheduled_deadline_misses']);self.assertEqual(s['arrival_gap_over_1p5_periods'],1)
    def test_device_counter_reset(self):
        r=fixture('device');[x.update(device_xruns_before='3',device_xruns_after='2') for x in r]
        with self.assertRaises(ValueError):summary(r,3)
if __name__=='__main__':unittest.main()
