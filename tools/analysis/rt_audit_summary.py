#!/usr/bin/env python3
"""Read the diagnostic CSV without confusing wake-up delay with DSP execution.
Windows GetThreadTimes is recorded but not classified against sub-ms budgets.
Never equate driver callback timing/spacing with hardware underruns.
"""
import argparse, csv, json, math, statistics
from pathlib import Path

def pct(values, p):
    if not values:
        return None
    vals = sorted(values)
    return vals[max(0, math.ceil(p * len(vals)) - 1)]

def summary(rows, expected=None):
    if not rows or (expected is not None and len(rows) != expected):
        raise ValueError('empty or incomplete run')
    config = ['mode', 'workload', 'rate', 'block', 'instances', 'monitor', 'qpc_frequency', 'device_xruns_before', 'device_xruns_after']
    first = rows[0]
    if any(any(r[k] != first[k] for k in config) for r in rows):
        raise ValueError('mixed configurations')
    rate, block = int(first['rate']), int(first['block'])
    if rate <= 0 or block <= 0: raise ValueError('invalid budget')
    budget = 1e9 * block / rate
    wall, dsp, cpu, start, schedule, cycles, thread_ids = [], [], [], [], [], [], set()
    for i,r in enumerate(rows):
        if int(r['index']) != i or int(r['frames']) != block or r['finite'] != '1':
            raise ValueError('missing, invalid or nonfinite callback')
        for dest,key in ((wall,'wall_ns'),(dsp,'dsp_ns'),(cpu,'cpu_ns'),(start,'start_ns'),(schedule,'scheduled_ns'),(cycles,'thread_cycles')):
            dest.append(int(r[key]))
        if not 0 <= dsp[-1] <= wall[-1] or (i and start[-1] <= start[-2]):
            raise ValueError('invalid timestamps')
        thread_ids.add(int(r['thread_id']))
    windows = int(first['qpc_frequency']) > 0
    cpu_usable = not windows and all(x >= 0 for x in cpu)
    cpu_misses = sum(x > budget for x in cpu) if cpu_usable else None
    late = [max(0,s-t) for s,t in zip(start,schedule)] if first['mode']=='paced' else []
    if late and (any(t < 0 for t in schedule) or any(b <= a for a,b in zip(schedule,schedule[1:]))):
        raise ValueError('missing or invalid pacing schedule')
    gap = [b-a for a,b in zip(start,start[1:])]
    x0,x1 = int(first['device_xruns_before']),int(first['device_xruns_after'])
    if x0 >= 0 and x1 >= 0 and x1 < x0: raise ValueError('driver counter reset')
    return {**{k:first[k] for k in config[:6]}, 'windows':len(rows), 'budget_us':budget/1000,
            'wall_median_us':statistics.median(wall)/1000,'wall_p99_us':pct(wall,.99)/1000,'wall_max_us':max(wall)/1000,
            'dsp_median_us':statistics.median(dsp)/1000,'dsp_p99_us':pct(dsp,.99)/1000,
            'processing_misses':sum(x>budget for x in wall), 'dsp_region_misses':sum(x>budget for x in dsp),
            'cpu_misses':cpu_misses, 'cpu_clock': 'Windows coarse; not classified' if windows else ('POSIX thread CPU' if cpu_usable else 'unavailable'),
            'cycles_p99':pct([x for x in cycles if x>=0],.99),'cycle_units':'raw thread cycles; not converted to time',
            'wakeup_p99_us':pct(late,.99)/1000 if late else None, 'wakeup_over_period':sum(x>budget for x in late) if late else None,
            'scheduled_deadline_misses':sum(l+w>budget for l,w in zip(late,wall)) if late else None,
            'arrival_gap_over_1p5_periods':sum(x>1.5*budget for x in gap) if first['mode']=='device' else None,
            'device_xrun_delta':x1-x0 if x0>=0 and x1>=0 else None, 'thread_ids':sorted(thread_ids)}

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('csv',type=Path,nargs='+');p.add_argument('--expected',type=int);p.add_argument('--output',type=Path);a=p.parse_args()
    result=[]
    for path in a.csv:
        with path.open(newline='') as f: result.append({'file':path.name,**summary(list(csv.DictReader(f)),a.expected)})
    text=json.dumps(result,indent=2,allow_nan=False)+'\n'
    if a.output: a.output.write_text(text,encoding='utf-8')
    else: print(text,end='')
if __name__=='__main__':main()
