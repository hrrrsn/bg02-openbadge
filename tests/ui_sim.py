#!/usr/bin/env python3
"""Run the badge UI on this PC and write a screenshot of each screen.
usage: ui_sim.py LVGL_DIR OUT_DIR   (LVGL_DIR = the SDK's apps/common/ui/lvgl_v8; needs ffmpeg)"""
import os, pathlib, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
here = pathlib.Path(__file__).resolve().parent
lv, out = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).resolve()
fw = here.parent / 'firmware/bg02'
out.mkdir(parents=True, exist_ok=True)
build = pathlib.Path(tempfile.gettempdir()) / 'openbadge-ui-sim'
build.mkdir(exist_ok=True)
# Pointers are twice as big here as on the badge, so give LVGL a bigger heap.
conf = re.sub(r'#define LV_MEM_SIZE \(44U', '#define LV_MEM_SIZE (88U', (lv / 'lv_conf.h').read_text(), count=1)
for gpu in ('LV_USE_GPU2D_JL', 'LV_USE_GPU_COMPRESS'):
    conf = re.sub(rf'#define {gpu}\s+1', f'#define {gpu} 0', conf)
if not (build / 'lv_conf.h').exists() or (build / 'lv_conf.h').read_text() != conf:
    (build / 'lv_conf.h').write_text(conf)
flags = ['-O1', '-g', '-w', '-Wno-implicit-function-declaration', '-DLV_CONF_INCLUDE_SIMPLE', '-DCONFIG_BADGE_BOARD_BG02', '-DCONFIG_BADGE_MENU', '-I', build, '-I', fw, '-I', lv]
# Chip headers LVGL and the UI include but this build does not use.
for n in ('audio_config.h', 'volume_node.h', 'gpu_port.h', 'cpu.h', 'perf_counter/perf_counter.h', 'ui/lcd/lcd_drive.h', 'lcd/lcd_conf.h'):
    (build / n).parent.mkdir(parents=True, exist_ok=True)
    if not (build / n).exists(): (build / n).write_text('')
def cc(src):
    obj = build / (str(src.relative_to(lv)).replace('/', '_') + '.o')
    if not obj.exists() or obj.stat().st_mtime < max(src.stat().st_mtime, (build / 'lv_conf.h').stat().st_mtime):
        r = subprocess.run(['cc', *flags, '-c', src, '-o', obj], capture_output=True, text=True)
        if r.returncode: return src, r.stderr
    return obj, None
with ThreadPoolExecutor(6) as ex:
    done = list(ex.map(cc, sorted((lv / 'src').rglob('*.c'))))
for src, err in done:
    if err: print('skip', src.relative_to(lv), err.splitlines()[0][-120:])
objs = [o for o, e in done if not e]
subprocess.run(['cc', *flags, here / 'ui_sim.c', *objs, '-lm', '-o', build / 'sim'], check=True)
ff = ['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi']
subprocess.run(ff + ['-i', 'gradients=s=240x240:c0=orange:c1=purple:d=1', '-frames:v', '1', '-pix_fmt', 'yuvj420p', build / 'a.jpg'], check=True)
subprocess.run(ff + ['-i', 'mandelbrot=s=240x240', '-frames:v', '1', '-pix_fmt', 'yuvj420p', build / 'b.jpg'], check=True)
subprocess.run(ff + ['-i', 'testsrc=s=240x240:r=5:d=1', '-c:v', 'mjpeg', '-pix_fmt', 'yuvj420p', build / 'c.avi'], check=True)
subprocess.run(ff + ['-i', 'testsrc=s=240x240', '-frames:v', '1', '-pix_fmt', 'yuvj444p', build / 'd.jpg'], check=True)
r = subprocess.run([build / 'sim', *(build / n for n in ('a.jpg', 'b.jpg', 'c.avi', 'd.jpg'))], env={**os.environ, 'OUT': str(out)})
if any(out.glob('*.ppm')):
    subprocess.run('for f in *.ppm; do ffmpeg -v error -y -i $f ${f%.ppm}.png && rm $f; done', shell=True, cwd=out, check=True)
sys.exit(r.returncode)
