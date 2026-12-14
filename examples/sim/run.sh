#!/usr/bin/env bash
#
# Copyright (c) 2026 Tim Wensky
# SPDX-License-Identifier: MIT
#
# builds the examples with IAR for Cortex-M4, or for the core in CORE, and
# runs each in the C-SPY simulator. an example holds when its protocol ends
# with the line "END ok".
#
# usage, from a Git Bash:
#
#   bash run.sh                every example, then doc/select_examples.cpp
#   bash run.sh 03 11          only these
#   ADD=<add> bash run.sh      the examples of the add-on library instead,
#                              microPlasma-add in the folder <add>
#
# environment:
#
#   DEVICE     folder of the CMSIS device headers of the STM32L4 (stm32l4xx.h,
#              stm32l4r5xx.h, system_stm32l4xx.h) - required. STM32CubeL4 has
#              them in Drivers/CMSIS/Device/ST/STM32L4xx/Include
#   IAR        folder of IAR EWARM, /c/iar/ewarm-9.70.1 unless given
#   OUT        folder for everything a run produces, $TEMP/microPlasma_examples
#              unless given. nothing is written beside the sources
#   LIMIT      seconds an example may run in the simulator, 120 unless given
#   EXAMPLES   folder of the examples, the folder above this one unless given
#   INCLUDE    further include folders of the examples, blank separated
#   ADD        folder of the add-on library microPlasma-add: its examples,
#              ADD/examples, are run instead of the kernel's, with ADD on the
#              include path
#   SWITCHES   switches of the configuration for every example, blank
#              separated <NAME>=<value>, ahead of those of its line "config:"
#              (mkcfg.py: a switch named twice takes the later value)
#   CORE       the core, M4 unless given: M3 (no FPU), M4 (FPU VFPv4_sp) or
#              M7 (FPU VFPv5_d16). compiler, assembler and simulator take it,
#              every configuration sets mP_CORTEX_Mx to match, and SWITCHES
#              must not name it. the simulated device stays the STM32L4R5ZI
#
# each example:
#
#   1. its line "config:" names the switches it needs. the template
#      configuration cfg/microPlasma_cfg.hpp is copied and they are set in
#      the copy (mkcfg.py); everything else is the template
#   2. the kernel, src/microIAR.s, vectors.c, entries.s, platform.cpp and the
#      example, the example with warnings as errors. the kernel is built once
#      per configuration
#   3. linked with sim.icf and semihosting
#   4. the simulator ignores MSR BASEPRI_MAX, a lock of the kernel would lock
#      nothing there: basepri_max.py writes a breakpoint for every one of them
#      that does in a macro what the instruction does on hardware. the image
#      stays as it was linked; on hardware this step does not exist
#   5. the run in C-SPY with sim.mac and those breakpoints. sim.mac orders the
#      tick and the interrupts of the examples; the device interrupts need the
#      device description of the STM32L4R5ZI that comes with EWARM
#
# in OUT/<example>: protocol.txt what the example printed, cspy.err what the
# simulator said (with the cycle count), build.txt the messages of the build,
# main.map and main.dis the linked image, run.mac the macro of the run, cfg/
# its configuration.

set -u

fail() { echo "RUN FAILED: $*" >&2; exit 2; }

HERE="$( cygpath -m "$( cd "$( dirname "$0" )" && pwd )" )"
MP="$( dirname "$( dirname "$HERE" )" )"
EXAMPLES="$( cygpath -m "${EXAMPLES:-$( dirname "$HERE" )}" )"
IAR="$( cygpath -m "${IAR:-/c/iar/ewarm-9.70.1}" )"
OUT="$( cygpath -m "${OUT:-$TEMP/microPlasma_examples}" )"
LIMIT="${LIMIT:-120}"

[ -n "${DEVICE:-}" ] || fail "DEVICE is not set: the folder of stm32l4xx.h"
DEVICE="$( cygpath -m "$DEVICE" )"

ICC="$IAR/arm/bin/iccarm.exe"
ASM="$IAR/arm/bin/iasmarm.exe"
LNK="$IAR/arm/bin/ilinkarm.exe"
DMP="$IAR/arm/bin/ielfdumparm.exe"
SPY="$IAR/common/bin/CSpyBat.exe"
DDF="$IAR/arm/config/debugger/ST/STM32L4R5ZI.ddf"
CMSIS="$IAR/arm/CMSIS/Core/Include"

case "${CORE:=M4}" in
    M3) CPU="--cpu Cortex-M3";                 SIMCPU="--cpu=Cortex-M3";                  CORTEX=3 ;;
    M4) CPU="--cpu Cortex-M4 --fpu VFPv4_sp";  SIMCPU="--cpu=Cortex-M4 --fpu=VFPv4_sp";   CORTEX=4 ;;
    M7) CPU="--cpu Cortex-M7 --fpu VFPv5_d16"; SIMCPU="--cpu=Cortex-M7 --fpu=VFPv5_d16";  CORTEX=7 ;;
    *)  fail "CORE is $CORE, not M3, M4 or M7" ;;
esac

case " ${SWITCHES:-}" in
    *[[:space:]]mP_CORTEX_Mx=*) fail "SWITCHES names mP_CORTEX_Mx: the core comes from CORE" ;;
esac

CXX="--c++ -e --no_exceptions --no_rtti -Ohs --silent -DSTM32L4 -DSTM32L4R5xx"

[ -x "$ICC" ]                     || fail "iccarm not found in $IAR"
[ -x "$SPY" ]                     || fail "CSpyBat not found in $IAR"
[ -f "$DDF" ]                     || fail "no device description at $DDF"
[ -f "$DEVICE/stm32l4xx.h" ]      || fail "no stm32l4xx.h in $DEVICE"
[ -f "$MP/microPlasma.cpp" ]      || fail "no kernel in $MP"
command -v python > /dev/null     || fail "python not found"

mkdir -p "$OUT" || fail "cannot create $OUT"

EXTRA=""
for d in ${INCLUDE:-}; do EXTRA="$EXTRA -I $( cygpath -m "$d" )"; done

if [ -n "${ADD:-}" ]; then
    ADD="$( cygpath -m "$ADD" )"
    [ -f "$ADD/mA_allocator.hpp" ] || fail "no add-on library in $ADD"
    EXAMPLES="$ADD/examples"
    EXTRA="$EXTRA -I $ADD"
fi

# the examples to run: all, or those named by number
LIST=()
if [ $# -eq 0 ]; then
    for f in "$EXAMPLES"/[0-9][0-9]_*.cpp; do [ -f "$f" ] && LIST+=( "$f" ); done
else
    for n in "$@"; do
        f=$( ls "$EXAMPLES"/$( printf "%02d" "$(( 10#$n ))" )_*.cpp 2> /dev/null | head -1 )
        [ -n "$f" ] || fail "no example $n in $EXAMPLES"
        LIST+=( "$f" )
    done
fi

[ ${#LIST[@]} -gt 0 ] || fail "no examples in $EXAMPLES"

# the switches an example names in its line "config:"
switches()
{
    sed -n 's/^ \* config:\(.*\)$/\1/p' "$1" | head -1 | sed 's/(none)//'
}

# a configuration and the kernel built for it, once per configuration:
# kernel <switches>  ->  sets CFG and KERNEL. mkcfg.py takes the switches in
# the order given, so a switch named twice keeps its later value; the folder
# is named after the switches in effect, sorted
kernel()
{
    local key dir

    key=$( printf '%s\n' "$@" | awk -F= 'NF { v[$1] = $0 } END { for( n in v ) print v[n] }' | sort | tr '\n' ' ' )
    dir="$OUT/kernel/$( echo "$key" | md5sum | cut -c1-12 )"
    CFG="$dir/cfg"
    KERNEL="$dir"

    if [ ! -f "$dir/entries.o" ]; then
        mkdir -p "$dir"
        python -B -I "$HERE/mkcfg.py" "$MP/cfg" "$CFG" "$@" > "$dir/cfg.txt" 2>&1 || { cat "$dir/cfg.txt"; return 1; }
        "$ICC" "$MP/microPlasma.cpp" $CXX $CPU -I "$CFG" -I "$MP" -I "$MP/inc" -I "$DEVICE" -I "$CMSIS" \
            -o "$dir/microPlasma.o" > "$dir/build.txt" 2>&1                                   || { cat "$dir/build.txt"; return 1; }
        "$ICC" "$HERE/platform.cpp" $CXX $CPU -o "$dir/platform.o" >> "$dir/build.txt" 2>&1   || { cat "$dir/build.txt"; return 1; }
        "$ICC" "$HERE/vectors.c" -e --silent $CPU -o "$dir/vectors.o" >> "$dir/build.txt" 2>&1 || { cat "$dir/build.txt"; return 1; }
        "$ASM" "$MP/src/microIAR.s" $CPU "-I$CFG" -S -o "$dir/microIAR.o" >> "$dir/build.txt" 2>&1 || { cat "$dir/build.txt"; return 1; }
        "$ASM" "$HERE/entries.s" $CPU -S -o "$dir/entries.o" >> "$dir/build.txt" 2>&1              || { cat "$dir/build.txt"; return 1; }
    fi
}

# one example: build, patch, run, judge. prints one line, returns 0 when it held
example()
{
    local src name dir sw n rc cycles

    src="$1"
    name="$( basename "$src" .cpp )"
    dir="$OUT/$name"
    rm -rf "$dir"; mkdir -p "$dir"

    sw="${SWITCHES:-} $( switches "$src" ) mP_CORTEX_Mx=$CORTEX"
    kernel $sw || { echo "$name: FAILED, kernel of the configuration [$sw]"; return 1; }
    cp -r "$CFG" "$dir/cfg"

    if ! "$ICC" "$src" $CXX --warnings_are_errors $CPU -I "$CFG" -I "$MP" -I "$MP/inc" -I "$HERE" $EXTRA \
             -I "$DEVICE" -I "$CMSIS" -o "$dir/main.o" > "$dir/build.txt" 2>&1; then
        echo "$name: FAILED to compile, see $dir/build.txt"; sed -n 1,30p "$dir/build.txt"; return 1
    fi

    if ! "$LNK" "$dir/main.o" "$KERNEL/microPlasma.o" "$KERNEL/microIAR.o" "$KERNEL/vectors.o" "$KERNEL/entries.o" "$KERNEL/platform.o" \
             --config "$HERE/sim.icf" --semihosting --entry __iar_program_start --silent \
             --map "$dir/main.map" -o "$dir/main.out" >> "$dir/build.txt" 2>&1; then
        echo "$name: FAILED to link, see $dir/build.txt"; sed -n 1,30p "$dir/build.txt"; return 1
    fi

    "$DMP" "$dir/main.out" --code -o "$dir/main.dis" > /dev/null || { echo "$name: FAILED, ielfdumparm"; return 1; }
    python -B -I "$HERE/basepri_max.py" "$dir/main.dis" "$dir/basepri.mac" > "$dir/basepri.txt" 2>&1 \
        || { echo "$name: FAILED, basepri_max.py"; cat "$dir/basepri.txt"; return 1; }
    cat "$HERE/sim.mac" "$dir/basepri.mac" > "$dir/run.mac"

    timeout "$LIMIT" "$SPY" "$IAR/arm/bin/armproc.dll" "$IAR/arm/bin/armsim2.dll" "$dir/main.out" \
        --plugin "$IAR/arm/bin/armLibsupportUniversal.dll" --macro "$dir/run.mac" \
        --backend --endian=little $SIMCPU --semihosting \
        -p "$DDF" --device=STM32L4R5ZI > "$dir/cspy.txt" 2> "$dir/cspy.err"
    rc=$?

    # the protocol: what the example printed, without the banner of C-SPY
    grep -v "IAR C-SPY Command Line Utility\|Copyright 2000\|CSpyBat terminating\|^\s*$" "$dir/cspy.txt" > "$dir/protocol.txt"
    cycles=$( grep -o "CYCLES [0-9]*" "$dir/cspy.err" "$dir/cspy.txt" 2> /dev/null | head -1 | sed 's/.*CYCLES //' )

    if grep -q "^END ok" "$dir/protocol.txt"; then
        echo "$name: ok, ${cycles:-?} cycles"
        return 0
    fi

    if [ $rc -eq 124 ]; then
        echo "$name: FAILED, no END within $LIMIT s"
    else
        echo "$name: FAILED, C-SPY exit $rc"
    fi

    sed 's/^/    /' "$dir/protocol.txt" | tail -20
    return 1
}

T0=$( date +%s )
failed=0

for src in "${LIST[@]}"; do
    example "$src" || failed=$(( failed + 1 ))
done

# the select examples of the manual have no main(): compiled only, for both
# modes of select, with the examples of the kernel
if [ $# -eq 0 ] && [ -z "${ADD:-}" ] && [ -f "$MP/doc/select_examples.cpp" ]; then
    for mode in 1 2; do
        kernel ${SWITCHES:-} "mP_SUPPORT_SELECT=$mode" "mP_CORTEX_Mx=$CORTEX" || { echo "select_examples: FAILED, kernel of select $mode"; failed=$(( failed + 1 )); continue; }
        if "$ICC" "$MP/doc/select_examples.cpp" $CXX --warnings_are_errors $CPU -I "$CFG" -I "$MP" -I "$MP/inc" \
               -I "$DEVICE" -I "$CMSIS" -o "$KERNEL/select_examples.o" > "$KERNEL/select_examples.txt" 2>&1; then
            echo "select_examples, select $mode: compiled"
        else
            echo "select_examples, select $mode: FAILED to compile, see $KERNEL/select_examples.txt"
            failed=$(( failed + 1 ))
        fi
    done
fi

echo "== ${#LIST[@]} examples on Cortex-$CORE, $failed failed, $(( $( date +%s ) - T0 )) s, output in $OUT"

[ $failed -eq 0 ]
