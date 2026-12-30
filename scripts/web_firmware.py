"""Builds firmware and puts it in web/firmware, for the Install page.

  python3 scripts/web_firmware.py             every board
  python3 scripts/web_firmware.py pico picow  just these PlatformIO envs
"""

import json
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ESP = {'esp32': 0x1000, 'esp32s2': 0x1000, 'esp32s3': 0, 'esp32c3': 0, 'esp32c3-native-usb': 0, 'esp32c6': 0}  # bootloader address
PICO = ['pico', 'picow', 'pico2', 'pico2w']
# Saved settings live between these two. The page must not write there.
NVS_START, NVS_END = 0x9000, 0xE000


def collect(env, version):
  build = os.path.join(ROOT, '.pio', 'build', env)
  out = os.path.join(ROOT, 'web', 'firmware', env)
  shutil.rmtree(out, ignore_errors=True)
  os.makedirs(out)
  info = {'version': version}
  if env in PICO:
    shutil.copy(os.path.join(build, 'firmware.uf2'), os.path.join(out, f'theremidi-{env}.uf2'))
    info['uf2'] = f'theremidi-{env}.uf2'
  else:
    with open(os.path.join(build, 'firmware.factory.bin'), 'rb') as f:
      image = f.read()
    start = ESP[env]
    assert image[start] == 0xE9 and image[0x10000] == 0xE9, f'{env}: images are not where they should be'
    assert image[0x8000:0x8002] == b'\xaa\x50', f'{env}: no partition table'
    assert set(image[NVS_START:NVS_END]) == {0xFF}, f'{env}: something is stored over the settings'
    info['parts'] = []
    for name, a, b in [('boot.bin', start, NVS_START), ('app.bin', NVS_END, len(image))]:
      with open(os.path.join(out, name), 'wb') as f:
        f.write(image[a:b])
      info['parts'].append({'file': name, 'address': a})
  with open(os.path.join(out, 'manifest.json'), 'w') as f:
    json.dump(info, f)


envs = sys.argv[1:] or [*ESP, *PICO]
for env in envs:
  if env not in ESP and env not in PICO:
    sys.exit(f'No board called {env}')
with open(os.path.join(ROOT, 'package.json')) as f:
  version = json.load(f)['version']
subprocess.run(['pio', 'run', *[a for env in envs for a in ('-e', env)]], cwd=ROOT, check=True)
for env in envs:
  collect(env, version)
