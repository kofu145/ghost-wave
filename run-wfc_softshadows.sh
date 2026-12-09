#!/bin/bash
# Regenerates and renders the Project 6 test cases.
# Run from the project directory:
#   ./run-final.sh          both sections
#   ./run-final.sh --wfc    only wave function collapse (generate cities + render)
#   ./run-final.sh --soft   only soft shadows (render template_inis/softshadow/*.ini)
set -u

RUN_WFC=false
RUN_SOFT=false
for arg in "$@"; do
  case "$arg" in
    --wfc)  RUN_WFC=true ;;
    --soft) RUN_SOFT=true ;;
    *) echo "Unknown option: $arg (use --wfc and/or --soft)"; exit 1 ;;
  esac
done
if ! $RUN_WFC && ! $RUN_SOFT; then RUN_WFC=true; RUN_SOFT=true; fi

# ---------- WFC test cases ----------
# preset: see src/wfc/presets.h (default if omitted)
# expect: "fail" if the test is supposed to find no solution
# Regenerated on every run with the current tileset weights.
# The *_maze files are frozen snapshots from the original weights (every rotation
# got the full base weight -> corner-heavy "maze" cities). They are not
# regenerated, only re-rendered from their saved scenefiles, for the
# before/after weights comparison.
WFC_TESTS=(
  # name                      w   d  seed  [preset]       [expect]
  "city_1x1_s1                1   1   1"
  "city_3x3_s1                3   3   1"
  "city_8x6_s1                8   6   1"
  "city_8x6_s2                8   6   2"
  "city_8x6_s3                8   6   3"
  "city_8x6_s4                8   6   4"
  "city_16x16_s1             16  16   1"
  # Constraints
  "ringroad_12x12_s1         12  12   1   ringroad"
  "ringroad_12x12_s2         12  12   2   ringroad"
  "plaza_9x9_s1               9   9   1   plaza"
  "plaza_9x9_s2               9   9   2   plaza"
  # Edge cases
  "loops_6x6_s1               6   6   1   loops"
  "loops_5x5_s1               5   5   1   loops          fail"
  "contradiction_12x12_s1    12  12   1   contradiction"
  "contradiction_12x12_s5    12  12   5   contradiction"
)

# Render settings used for any .ini this script has to create
CANVAS_W=1000
CANVAS_H=800

# ---------- Locate the executable (Release preferred, Debug as fallback) ----------
find_qt_bin_windows() {
  local qt_dir="C:/Qt"
  local qt_bin=$(find "$qt_dir" -type d -name "bin" -print -quit 2>/dev/null)
  [ -n "$qt_bin" ] && echo "$qt_bin" || { echo "Error: Qt bin directory not found." >&2; exit 1; }
}
if [[ "$OSTYPE" == "msys" || "$OSTYPE" == "cygwin" || "$OSTYPE" == "win32" ]]; then
  export PATH="$(find_qt_bin_windows):$PATH"
fi

BUILD_DIR=$(find build -type d -name "build-projects_*-Release" -print -quit)
[ -z "$BUILD_DIR" ] && BUILD_DIR=$(find build -type d -name "build-projects_*-Debug" -print -quit)
if [ -z "$BUILD_DIR" ]; then
  echo "Error: no build directory found. Build the project in Qt Creator first."
  exit 1
fi
EXE="$BUILD_DIR/projects_ray"
[ -f "$EXE.exe" ] && EXE="$EXE.exe"
if [ ! -x "$EXE" ]; then
  echo "Error: executable not found at $EXE"
  exit 1
fi
echo "Using $EXE"

# Warn if any source file is newer than the executable (forgot to rebuild)
NEWER=$(find src CMakeLists.txt -newer "$EXE" -type f \( -name "*.cpp" -o -name "*.h" -o -name "CMakeLists.txt" \) | head -5)
if [ -n "$NEWER" ]; then
  echo "WARNING: these files changed after $EXE was built:"
  echo "$NEWER" | sed 's/^/  /'
  read -r -p "Rebuild in Qt Creator first. Continue anyway? [y/N] " ans
  [[ "$ans" == "y" || "$ans" == "Y" ]] || exit 1
fi

FAILED=0

# =====================================================================
# Wave function collapse
# =====================================================================
if $RUN_WFC; then

SCENE_DIR="scenefiles/wfc"
INI_DIR="template_inis/wfc"
OUT_DIR="student_outputs/wfc"
mkdir -p "$SCENE_DIR" "$INI_DIR" "$OUT_DIR"

write_ini() {  # name -> creates template_inis/wfc/<name>.ini if it doesn't exist yet
  local name=$1 ini="$INI_DIR/$1.ini"
  [ -f "$ini" ] && return
  cat > "$ini" <<INI
[IO]
    scene = $SCENE_DIR/$name.json
    output = $OUT_DIR/$name.png

[Canvas]
    width = $CANVAS_W
    height = $CANVAS_H

[Feature]
    shadows = true
    reflect = false
    refract = false
    texture = true
    texture-filter = bilinear
    parallax = true
    parallel = true
    super-sample = true
    post-process = false
    acceleration = true
    depthoffield = true
    motionblur = true
    hdr = true

[Settings]
    samples-per-pixel = 256
    super-sampler-pattern = halton
    intensity = 0.4
    exposure = 3
    maximum-recursive-depth = 4
INI
  echo "  created $ini"
}

# Generate cities + logs
echo; echo "== Generating WFC cities =="
for t in "${WFC_TESTS[@]}"; do
  [[ "$t" =~ ^[[:space:]]*# ]] && continue
  read -r name w d seed preset expect <<< "$t"
  preset=${preset:-default}
  expect=${expect:-ok}
  json="$SCENE_DIR/$name.json"
  log="$OUT_DIR/$name.txt"
  rm -f "$json"
  echo "-- $name (${w}x${d}, seed $seed, $preset)"
  if ! "$EXE" --wfc "$w" "$d" "$seed" "$json" "$preset" > "$log" 2>&1; then
    echo "   ERROR (see $log)"; FAILED=1; continue
  fi
  grep -E "^solved:" "$log" | sed 's/^/   /'
  if [ -f "$json" ]; then
    if [ "$expect" = "fail" ]; then echo "   UNEXPECTED: expected no solution"; FAILED=1; fi
    write_ini "$name"
  else
    if [ "$expect" = "fail" ]; then echo "   no solution, as expected: PASS"
    else echo "   UNEXPECTED: no solution"; FAILED=1; fi
  fi
done

# Reproducibility check, same seed twice
echo; echo "== Reproducibility (8x6, seed 1, run twice) =="
"$EXE" --wfc 8 6 1 /tmp/wfc_repro.json default > /tmp/wfc_repro.txt 2>&1
if diff -q <(grep -v "^Wrote" "$OUT_DIR/city_8x6_s1.txt") <(grep -v "^Wrote" /tmp/wfc_repro.txt) > /dev/null \
   && diff -q "$SCENE_DIR/city_8x6_s1.json" /tmp/wfc_repro.json > /dev/null; then
  echo "   identical grid and scenefile: PASS" | tee "$OUT_DIR/reproducibility.txt"
else
  echo "   outputs differ: FAIL" | tee "$OUT_DIR/reproducibility.txt"
  FAILED=1
fi

# Render every WFC.ini 
echo; echo "== Rendering WFC cities =="
for ini in "$INI_DIR"/*.ini; do
  echo "-- $ini"
  start=$(date +%s)
  "$EXE" "$ini"
  echo "   $(( $(date +%s) - start ))s"
done

fi  # RUN_WFC

# =====================================================================
# Soft shadows
# =====================================================================
if $RUN_SOFT; then
  mkdir -p student_outputs/softshadow
  echo; echo "== Rendering soft shadow scenes =="
  for ini in template_inis/softshadow/*.ini; do
    echo "-- $ini"
    start=$(date +%s)
    "$EXE" "$ini"
    echo "   $(( $(date +%s) - start ))s"
  done
fi  # RUN_SOFT

echo
if $RUN_WFC; then
  [ $FAILED -eq 0 ] && echo "All WFC tests generated." || echo "Some WFC tests failed; check the logs above."
fi
$RUN_SOFT && echo "Soft shadow renders are in student_outputs/softshadow/."
