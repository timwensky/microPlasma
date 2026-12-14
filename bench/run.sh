#!/usr/bin/env bash
#
# Copyright (c) 2026 Tim Wensky
# SPDX-License-Identifier: MIT
#
# builds the measurements with IAR and runs them, on an STM32L4S5 / STM32L4R5
# through an ST-LINK, or in the C-SPY simulator to check the flow.
#
# usage, from a Git Bash:
#
#   bash run.sh hw [<clock>]        on the board: 120 (default) or 80 MHz
#   bash run.sh sim                 in the simulator: the flow only, the
#                                   numbers mean nothing there
#   bash run.sh freertos [<clock>]  the same measurements against FreeRTOS,
#                                   on the board
#
# every run builds three images, one per configuration of the kernel:
#   base       the template configuration cfg/microPlasma_cfg.hpp as it is
#   select     mP_SUPPORT_SELECT=1, for the measurements of select()
#   tickless   mP_TICKLESS_MODE=1, for the cost of a tick
# the other measurements run in base only, so that no switch changes them.
# FreeRTOS has its images alike: base, select with queue sets, tick with a
# SysTick handler that times the one of FreeRTOS (freertos/FreeRTOSConfig.h).
#
# environment:
#
#   DEVICE   folder of the CMSIS device headers of the STM32L4 (stm32l4xx.h) -
#            required. STM32CubeL4 has them in
#            Drivers/CMSIS/Device/ST/STM32L4xx/Include
#   FREERTOS folder of the FreeRTOS kernel (tasks.c, include/, portable/) -
#            required for run.sh freertos. it is not part of this repository
#   IAR      folder of IAR EWARM, /c/iar/ewarm-9.70.1 unless given
#   OUT      folder for everything a run produces, $TEMP/microPlasma_bench
#            unless given. nothing is written beside the sources
#   LIMIT    seconds an image may run, 300 unless given
#
# the protocol of each image is OUT/<configuration>/protocol.txt; all lines
# beginning with "bench" together are OUT/bench.txt, which table.py turns into
# the tables of README.md.

set -u

fail() { echo "RUN FAILED: $*" >&2; exit 2; }

MODE="${1:-}"
CLOCK="${2:-120}"
[ "$MODE" = hw ] || [ "$MODE" = sim ] || [ "$MODE" = freertos ] || fail "usage: run.sh hw [120|80] | run.sh sim | run.sh freertos [120|80]"

HERE="$( cygpath -m "$( cd "$( dirname "$0" )" && pwd )" )"
MP="$( dirname "$HERE" )"
SIM="$MP/examples/sim"
IAR="$( cygpath -m "${IAR:-/c/iar/ewarm-9.70.1}" )"
OUT="$( cygpath -m "${OUT:-$TEMP/microPlasma_bench}" )"
LIMIT="${LIMIT:-300}"

# C-SPY ends a run that takes longer than LIMIT itself, and leaves the probe in
# order. timeout is only the last resort, a minute later: killing C-SPY in the
# middle of a session can hang the ST-LINK until it is plugged in anew
MILLIS=$(( LIMIT * 1000 ))
GRACE=$(( LIMIT + 60 ))

[ -n "${DEVICE:-}" ] || fail "DEVICE is not set: the folder of stm32l4xx.h"
DEVICE="$( cygpath -m "$DEVICE" )"

ICC="$IAR/arm/bin/iccarm.exe"
ASM="$IAR/arm/bin/iasmarm.exe"
LNK="$IAR/arm/bin/ilinkarm.exe"
DMP="$IAR/arm/bin/ielfdumparm.exe"
SPY="$IAR/common/bin/CSpyBat.exe"
DDF="$IAR/arm/config/debugger/ST/STM32L4S5ZI.ddf"
CMSIS="$IAR/arm/CMSIS/Core/Include"

CPU="--cpu Cortex-M4 --fpu VFPv4_sp"
CXX="--c++ -e --no_exceptions --no_rtti -Ohs --silent -DSTM32L4 -DSTM32L4S5xx"
CC="-e -Ohs --silent"

[ -x "$ICC" ]                 || fail "iccarm not found in $IAR"
[ -f "$DEVICE/stm32l4xx.h" ]  || fail "no stm32l4xx.h in $DEVICE"
command -v python > /dev/null || fail "python not found"

if [ "$MODE" = freertos ]; then
    [ -n "${FREERTOS:-}" ] || fail "FREERTOS is not set: the folder of the FreeRTOS kernel"
    FREERTOS="$( cygpath -m "$FREERTOS" )"
    PORT="$FREERTOS/portable/IAR/ARM_CM4F"
    [ -f "$FREERTOS/tasks.c" ] && [ -f "$PORT/port.c" ] || fail "no FreeRTOS kernel with the IAR port ARM_CM4F in $FREERTOS"
    FINC="-I $HERE/freertos -I $FREERTOS/include -I $PORT"
fi

mkdir -p "$OUT" || fail "cannot create $OUT"
: > "$OUT/bench.txt"

if [ "$MODE" = sim ]; then
    EXTRA="-DBENCH_SIM"
else
    EXTRA="-DBENCH_CLOCK=$CLOCK"
fi

# run an image on the board: hardware <dir>
hardware()
{
    local dir="$1"

    timeout "$GRACE" "$SPY" "$IAR/arm/bin/armproc.dll" "$IAR/arm/bin/armstlink.dll" "$dir/main.out" \
        --plugin "$IAR/arm/bin/armLibsupportUniversal.dll" --timeout "$MILLIS" \
        --device_macro "$IAR/arm/config/debugger/ST/STM32L4xx.dmac" \
        --flash_loader "$IAR/arm/config/flashloader/ST/FlashSTM32L4SxxI.board" \
        --backend --endian=little --cpu=Cortex-M4 --fpu=VFPv4_SP -p "$DDF" --semihosting \
        --device=STM32L4S5ZI --drv_interface=SWD --stlink_reset_strategy=0,0 \
        --drv_catch_exceptions=0x000 --drv_debug_ap=0 > "$dir/cspy.txt" 2> "$dir/cspy.err"
}

# what an image printed: collect <name> <dir> <exit code of C-SPY>
collect()
{
    local name="$1" dir="$2" rc="$3"

    grep -v "IAR C-SPY Command Line Utility\|Copyright 2000\|CSpyBat terminating\|^\s*$" "$dir/cspy.txt" > "$dir/protocol.txt"
    grep "^bench" "$dir/protocol.txt" >> "$OUT/bench.txt"
    grep "bytes of" "$dir/main.map" | sed "s/^ */$name: /" >> "$OUT/sizes.txt"

    if grep -q "^END" "$dir/protocol.txt"; then
        echo "$name: done, $( grep -c '^bench' "$dir/protocol.txt" ) lines"
        return 0
    fi

    echo "$name: FAILED, C-SPY exit $rc"
    sed 's/^/    /' "$dir/protocol.txt" | tail -15
    tail -5 "$dir/cspy.err" | sed 's/^/    /'
    return 1
}

# build and run one configuration: image <name> <switches>
image()
{
    local name="$1" dir="$OUT/$1" rc
    shift

    rm -rf "$dir"; mkdir -p "$dir"

    python -B -I "$SIM/mkcfg.py" "$MP/cfg" "$dir/cfg" "$@" > "$dir/cfg.txt" 2>&1 || { cat "$dir/cfg.txt"; return 1; }

    local INC="-I $dir/cfg -I $MP -I $MP/inc -I $HERE -I $DEVICE -I $CMSIS"

    {
        "$ICC" "$MP/microPlasma.cpp" $CXX $CPU $INC -o "$dir/microPlasma.o"                        &&
        "$ICC" "$HERE/main.cpp" $CXX $EXTRA --warnings_are_errors $CPU $INC -o "$dir/main.o"        &&
        "$ASM" "$MP/src/microIAR.s" $CPU "-I$dir/cfg" -S -o "$dir/microIAR.o"
    } > "$dir/build.txt" 2>&1 || { echo "$name: FAILED to build, see $dir/build.txt"; sed -n 1,30p "$dir/build.txt"; return 1; }

    if [ "$MODE" = sim ]; then
        {
            "$ICC" "$SIM/vectors.c" -e --silent $CPU -o "$dir/vectors.o"             &&
            "$ICC" "$SIM/platform.cpp" $CXX $CPU -o "$dir/platform.o"                &&
            "$ASM" "$SIM/entries.s" $CPU -S -o "$dir/entries.o"                      &&
            "$LNK" "$dir/main.o" "$dir/microPlasma.o" "$dir/microIAR.o" "$dir/vectors.o" "$dir/entries.o" "$dir/platform.o" \
                   --config "$SIM/sim.icf" --semihosting --entry __iar_program_start --silent \
                   --map "$dir/main.map" -o "$dir/main.out"
        } >> "$dir/build.txt" 2>&1 || { echo "$name: FAILED to link, see $dir/build.txt"; sed -n 1,30p "$dir/build.txt"; return 1; }

        "$DMP" "$dir/main.out" --code -o "$dir/main.dis" > /dev/null
        python -B -I "$SIM/basepri_max.py" "$dir/main.dis" "$dir/basepri.mac" > /dev/null || return 1

        # the simulator has no DWT: a read of DWT->CYCCNT gets the cycle count
        # of the simulator, so the logic of the measurements can be checked.
        # these are not the cycles of a real core
        {
            cat "$SIM/sim.mac"
            sed '$d' "$dir/basepri.mac"
            printf '    __setSimBreak( "0xE0001004", "R", "cyccnt()" );\n}\n\n'
            printf 'cyccnt()\n{\n    __writeMemory32( #CYCLECOUNTER, 0xE0001004, "Memory" );\n}\n'
        } > "$dir/run.mac"

        timeout "$GRACE" "$SPY" "$IAR/arm/bin/armproc.dll" "$IAR/arm/bin/armsim2.dll" "$dir/main.out" \
            --plugin "$IAR/arm/bin/armLibsupportUniversal.dll" --macro "$dir/run.mac" --timeout "$MILLIS" \
            --backend --endian=little --cpu=Cortex-M4 --fpu=VFPv4_sp --semihosting \
            -p "$DDF" --device=STM32L4S5ZI > "$dir/cspy.txt" 2> "$dir/cspy.err"
        rc=$?
    else
        {
            "$ICC" "$HERE/board/vectors.c" -e --silent $CPU -o "$dir/vectors.o"                           &&
            "$ICC" "$HERE/board/stm32l4s5.cpp" $CXX $CPU -I "$DEVICE" -I "$CMSIS" -o "$dir/board.o"     &&
            "$LNK" "$dir/main.o" "$dir/microPlasma.o" "$dir/microIAR.o" "$dir/vectors.o" "$dir/board.o" \
                   --config "$HERE/board/stm32l4s5.icf" --semihosting --entry __iar_program_start --silent \
                   --map "$dir/main.map" -o "$dir/main.out"
        } >> "$dir/build.txt" 2>&1 || { echo "$name: FAILED to link, see $dir/build.txt"; sed -n 1,30p "$dir/build.txt"; return 1; }

        hardware "$dir"
        rc=$?
    fi

    collect "$name" "$dir" "$rc"
}

# the smallest program with the kernel, built with the base configuration and
# linked only: its map gives the code and data the kernel costs
minimal()
{
    local dir="$OUT/minimal" INC
    rm -rf "$dir"; mkdir -p "$dir"
    INC="-I $OUT/base/cfg -I $MP -I $MP/inc -I $DEVICE -I $CMSIS"

    {
        "$ICC" "$MP/microPlasma.cpp" $CXX $CPU $INC -o "$dir/microPlasma.o"                       &&
        "$ICC" "$HERE/minimal.cpp" $CXX --warnings_are_errors $CPU $INC -o "$dir/main.o"           &&
        "$ASM" "$MP/src/microIAR.s" $CPU "-I$OUT/base/cfg" -S -o "$dir/microIAR.o"                  &&
        "$ICC" "$HERE/board/vectors.c" -e --silent $CPU -o "$dir/vectors.o"                         &&
        "$LNK" "$dir/main.o" "$dir/microPlasma.o" "$dir/microIAR.o" "$dir/vectors.o" \
               --config "$HERE/board/stm32l4s5.icf" --entry __iar_program_start --silent \
               --map "$dir/main.map" -o "$dir/main.out"
    } > "$dir/build.txt" 2>&1 || { echo "minimal: FAILED to build, see $dir/build.txt"; sed -n 1,30p "$dir/build.txt"; return 1; }

    grep "bytes of" "$dir/main.map" | sed "s/^ */minimal: /" >> "$OUT/sizes.txt"
    echo "minimal: built"
}

# the kernel of FreeRTOS, built into <dir> with the switches of an image:
# rtos_kernel <dir> <switches>
rtos_kernel()
{
    local dir="$1" f
    shift

    for f in tasks queue list timers event_groups; do
        "$ICC" "$FREERTOS/$f.c" $CC $CPU "$@" $FINC -o "$dir/$f.o" || return 1
    done

    "$ICC" "$FREERTOS/portable/MemMang/heap_4.c" $CC $CPU "$@" $FINC -o "$dir/heap_4.o"         &&
    "$ICC" "$PORT/port.c" $CC $CPU "$@" $FINC -o "$dir/port.o"                                  &&
    "$ASM" "$PORT/portasm.s" $CPU "$@" "-I$HERE/freertos" "-I$PORT" -S -o "$dir/portasm.o"
}

RTOS_OBJECTS="tasks.o queue.o list.o timers.o event_groups.o heap_4.o port.o portasm.o"

# build and run one image against FreeRTOS: rtos_image <name> <switches>
rtos_image()
{
    local name="$1" dir="$OUT/$1" rc o objects=""
    shift

    rm -rf "$dir"; mkdir -p "$dir"

    for o in $RTOS_OBJECTS; do objects="$objects $dir/$o"; done

    {
        rtos_kernel "$dir" "$@"                                                                        &&
        "$ICC" "$HERE/freertos/main.cpp" $CXX $EXTRA -DBENCH_FREERTOS "$@" --warnings_are_errors $CPU \
               -I "$HERE" $FINC -I "$DEVICE" -I "$CMSIS" -o "$dir/main.o"                               &&
        "$ICC" "$HERE/board/vectors.c" -e --silent $CPU -o "$dir/vectors.o"                             &&
        "$ICC" "$HERE/board/stm32l4s5.cpp" $CXX $CPU -I "$DEVICE" -I "$CMSIS" -o "$dir/board.o"         &&
        "$LNK" "$dir/main.o" $objects "$dir/vectors.o" "$dir/board.o" \
               --config "$HERE/board/stm32l4s5.icf" --semihosting --entry __iar_program_start --silent \
               --map "$dir/main.map" -o "$dir/main.out"
    } > "$dir/build.txt" 2>&1 || { echo "$name: FAILED to build, see $dir/build.txt"; sed -n 1,30p "$dir/build.txt"; return 1; }

    hardware "$dir"
    rc=$?

    collect "$name" "$dir" "$rc"
}

# the smallest program with FreeRTOS, as minimal() above
rtos_minimal()
{
    local dir="$OUT/minimal" o objects=""
    rm -rf "$dir"; mkdir -p "$dir"

    for o in $RTOS_OBJECTS; do objects="$objects $dir/$o"; done

    {
        rtos_kernel "$dir"                                                                             &&
        "$ICC" "$HERE/freertos/minimal.cpp" $CXX --warnings_are_errors $CPU \
               $FINC -I "$DEVICE" -I "$CMSIS" -o "$dir/main.o"                                          &&
        "$ICC" "$HERE/board/vectors.c" -e --silent $CPU -o "$dir/vectors.o"                             &&
        "$LNK" "$dir/main.o" $objects "$dir/vectors.o" \
               --config "$HERE/board/stm32l4s5.icf" --entry __iar_program_start --silent \
               --map "$dir/main.map" -o "$dir/main.out"
    } > "$dir/build.txt" 2>&1 || { echo "minimal: FAILED to build, see $dir/build.txt"; sed -n 1,30p "$dir/build.txt"; return 1; }

    grep "bytes of" "$dir/main.map" | sed "s/^ */minimal: /" >> "$OUT/sizes.txt"
    echo "minimal: built"
}

: > "$OUT/sizes.txt"
failed=0

if [ "$MODE" = freertos ]; then
    rtos_image base                       || failed=$(( failed + 1 ))
    rtos_image select -DBENCH_SELECT      || failed=$(( failed + 1 ))
    rtos_image tick   -DBENCH_TICK        || failed=$(( failed + 1 ))
    rtos_minimal                          || failed=$(( failed + 1 ))
else
    image base                            || failed=$(( failed + 1 ))
    image select   mP_SUPPORT_SELECT=1    || failed=$(( failed + 1 ))
    image tickless mP_TICKLESS_MODE=1     || failed=$(( failed + 1 ))
    minimal                               || failed=$(( failed + 1 ))
fi

echo "== $MODE, $failed failed, results in $OUT/bench.txt"

[ $failed -eq 0 ]
