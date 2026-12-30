#!/bin/sh
# Makes the STL files for one or more presets from theremidi.json.
#   npm run case                       list the presets
#   npm run case -- s3-zero-rod-loop   files go in case/stl/s3-zero-rod-loop
set -e
cd "$(dirname "$0")"

if [ $# -eq 0 ]; then
  echo 'Presets:'
  sed -n 's/^    "\(.*\)": {$/  \1/p' theremidi.json
  exit 0
fi

for preset in "$@"; do
  if ! grep -q "^    \"$preset\": {" theremidi.json; then
    echo "No preset called $preset" >&2
    exit 1
  fi
  mkdir -p "stl/$preset"
  for part in test body lid clamps; do
    log=$(openscad -p theremidi.json -P "$preset" -D "part=\"$part\"" -o "stl/$preset/$part.stl" theremidi.scad 2>&1) || {
      echo "$log" >&2
      exit 1
    }
  done
  echo "case/stl/$preset"
  echo "$log" | sed -n 's/^ECHO: "\(.*\)"$/  \1/p'
done
