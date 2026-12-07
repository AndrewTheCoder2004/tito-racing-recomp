"""Run each original level and replay touch events through SDL's event queue."""
import argparse
import concurrent.futures
import json
import subprocess
from pathlib import Path

from PIL import Image


def run_level(executable, output, level):
    trace = output/f'level{level}.jsonl'
    bmp = output/f'level{level}.bmp'
    save = output/f'save{level}'
    save.mkdir(exist_ok=True)
    command = [str(executable), '--headless', '--fast', '--test-level', str(level),
               '--save', str(save), '--frames', '340', '--trace', str(trace), '--capture', str(bmp)]
    result = subprocess.run(command, capture_output=True, text=True, timeout=300)
    if result.returncode:
        raise AssertionError(f'Level {level}: {result.stdout}\n{result.stderr}')
    frames = [json.loads(line) for line in trace.read_text().splitlines()]
    assert any(f['line'] == 556 and f['level'] == level and f['distance'] < -1000 for f in frames), frames[-1]
    with Image.open(bmp) as image:
        assert len(image.getcolors(800*600)) > 128, 'Rendered frame is blank'
        image.save(output/f'level{level}.png')
    return dict(level=level, frames=len(frames), max_distance=max(-f['distance'] for f in frames),
                falling_observed=any(f['falling'] for f in frames))


def controls(executable, output):
    report = {}
    # A lane change can legitimately leave the track. Start each action in a
    # fresh race so a fall does not prevent the next input from being handled.
    for name, button, action in [('jump',3,5),('left',1,-1),('right',2,1),('menu',4,None)]:
        script = output/f'touch-{name}.txt'
        # Down/up in the same poll also verifies quick taps are not lost.
        script.write_text(f'170 {button} 1\n170 {button} 0\n')
        trace = output/f'touch-{name}.jsonl'
        result = subprocess.run([str(executable), '--headless', '--fast', '--test-level', '1',
                                 '--save',str(output/'save1'), '--frames', '215',
                                 '--size', '1200', '600',
                                 '--input', str(script), '--trace', str(trace)],
                                capture_output=True, text=True, timeout=300)
        assert result.returncode == 0, result.stderr
        frames = [json.loads(line) for line in trace.read_text().splitlines()]
        if action is not None:
            assert any(f['action']==action for f in frames), f'Touch {name} did not reach original game logic'
        else:
            assert any(f['line'] < 139 for f in frames if f['frame'] >= 170), 'Menu button did not return to selection'
        if name == 'jump':
            assert any(f['animation']>20 for f in frames), 'Cart jump animation never advanced'
            assert any(f['frame']>170 and f['action']==0 for f in frames), 'Jump never completed'
            report['animation'] = True
        report[name] = True
    return report


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('executable',type=Path)
    ap.add_argument('--output',type=Path,required=True)
    ap.add_argument('--jobs',type=int,default=2,choices=range(1,7))
    args = ap.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    exe, output = args.executable.resolve(),args.output.resolve()
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        levels = list(pool.map(lambda level: run_level(exe,output,level),range(1,7)))
    report = dict(levels=levels,controls=controls(exe,output))
    (output/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
