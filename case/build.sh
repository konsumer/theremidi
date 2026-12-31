#!/bin/sh
# Makes the STL files for one or more presets from theremidi.json.
#   npm run case                       list the presets
#   npm run case -- perfboard          the small case, in case/stl/perfboard
#   npm run case -- s3-zero-rod-loop   files go in case/stl/s3-zero-rod-loop
set -e
cd "$(dirname "$0")"

if [ $# -eq 0 ]; then
  echo 'Small case:'
  echo '  perfboard'
  echo 'Presets of the large case:'
  sed -n 's/^    "\(.*\)": {$/  \1/p' theremidi.json
  exit 0
fi

for preset in "$@"; do
  parts='test body lid clamps'
  source=theremidi.scad
  if [ "$preset" = perfboard ]; then
    parts='base lid'
    source=perfboard.scad
  fi
  if [ "$preset" != perfboard ] && ! grep -q "^    \"$preset\": {" theremidi.json; then
    echo "No preset called $preset" >&2
    exit 1
  fi
  mkdir -p "stl/$preset"
  for part in $parts; do
    set -- -D "part=\"$part\"" -o "stl/$preset/$part.stl"
    [ "$preset" = perfboard ] || set -- "$@" -p theremidi.json -P "$preset"
    log=$(openscad "$@" "$source" 2>&1) || {
      echo "$log" >&2
      exit 1
    }
  done
  echo "case/stl/$preset"
  echo "$log" | sed -n 's/^ECHO: "\(.*\)"$/  \1/p'
done
