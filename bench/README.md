# microPlasma measurements

Programs that measure what the kernel costs, on an STM32L4S5 or STM32L4R5 with
an ST-LINK. They need nothing of the board but the chip and the debug port:
the clock comes from the internal MSI through the PLL, no crystal. Whatever
the option bytes of the chip say, the programs run: they point the vector
table at their own (with `BFB2` set, address 0 shows the system bootloader),
and an independent watchdog started in hardware (`IWDG_SW` = 0) is stretched
to about 32 s and refreshed after every measurement.

The same measurements run against FreeRTOS as well, on the same board with the
same compiler; the comparison is at the end of this page.

## What is measured

| Group | Measurements |
|---|---|
| Task switch | `Yield()` between two tasks of one priority, and with no other task ready; a semaphore, a signal, a notification, a queue, a mailbox, a stack, a dynqueue and flags waking a more urgent task; the semaphore with both tasks using the FPU |
| The whole round | each of those wakes until it returns: the woken task has taken the item and waits again, the waking task runs on |
| Waking a less urgent task | the same wakes when the waiting task is less urgent: it only becomes ready, no switch follows |
| Interrupts | from a software trigger (`NVIC->STIR`) to the first line of the handler; to the task the handler wakes; the latency of an interrupt above the barrier of the kernel (more urgent than `mP_NVIC_HIGHEST_PRIORITY`) and of one below it, at `mP_NVIC_LOWEST_PRIORITY`, the least urgent priority an interrupt of the application should have, each over 100 000 interrupts while two tasks keep the kernel busy |
| Primitives | every primitive without contention: give and take, lock and unlock, set and wait |
| Locks with a waiting task | `mP::lock` and `mP::mutexslim` held by a less urgent task while a more urgent one asks for them: handing over to the holder, back to the waiting task, and the whole wait while a third task between them wants to compute |
| Data transfer | queue (`uint32_t`, 64 bytes, a moved `std::string`), mailbox, stack, dynqueue, list, mempool |
| The heap | `new` and `delete` of 16, 128 and 1024 bytes, each timed by itself; `delete` while the garbage list is full; `new` with holes in front of the free block |
| `select()` | over 2, 4 and 8 queues, the item in the first or the last; sending the item into a watched queue; a task waiting in `select()` over 2 and 8 queues woken by a send into the last, and its whole round; over 8 queues with a false alarm in each of the seven before the one with the item; over 2 queues, the first holding two items, while a more urgent task waits on the same selector for another queue |
| Time | the cost of a tick with 0, 1, 8, 32 waiting tasks; the interval between wake-ups of `DelayUntil()` and of a timer |
| Scheduling | the task switch with 1, 2, 8, 28 priorities holding ready tasks |
| Sizes | the control block behind every handle; code and data of a minimal program |

## How

- **Counter:** `DWT->CYCCNT`, the cycle counter of the core. A measurement
  reads it before and after; what reading it twice costs is taken off.
- **Statistics:** every measurement runs 1 000 times; minimum, mean and
  maximum. The tick runs as in operation: the minimum is the undisturbed case,
  the maximum shows what a tick in between costs.
- **Output:** after each group, through semihosting into the Terminal I/O of
  C-SPY, one line per measurement. The lines of a group are collected and
  written in one piece: on the board each write stops the core until the
  debugger has fetched it.
- **Clock:** 120 MHz (range 1 boost, 5 wait states, ART accelerator on), and
  80 MHz (range 1 normal, 3 wait states) for comparison.
- **Configurations:** the template configuration for everything but
  `select()` (`mP_SUPPORT_SELECT=1`) and the tick (`mP_TICKLESS_MODE=1`), each
  a build of its own, so that no switch changes the other numbers.
- **The FPU:** a task that has used it once keeps its FPU registers, and every
  later switch of that task saves and restores them. Only the measurement
  with the FPU uses it, and it runs last.

The program is built like an application: one object owns every group, each
group owns its tasks and objects as members, created in its constructor -
microPlasma is up before `main()`, a task can be created anywhere.

## Running them

From a Git Bash, the board at the ST-LINK:

```bash
DEVICE=<folder of stm32l4xx.h> bash bench/run.sh hw          # 120 MHz
DEVICE=<folder of stm32l4xx.h> bash bench/run.sh hw 80       # 80 MHz
python -B -I bench/table.py <OUT of the first>/bench.txt <OUT of the second>/bench.txt
```

The same against FreeRTOS, its kernel in a folder of its own (it is not part
of this repository):

```bash
FREERTOS=<folder of the FreeRTOS kernel> DEVICE=<folder of stm32l4xx.h> bash bench/run.sh freertos      # 120 MHz
FREERTOS=<folder of the FreeRTOS kernel> DEVICE=<folder of stm32l4xx.h> bash bench/run.sh freertos 80   # 80 MHz
python -B -I bench/table.py <OUT of microPlasma>/bench.txt <OUT of FreeRTOS>/bench.txt
```

`run.sh sim` runs the measurements of microPlasma in the C-SPY simulator to
check the flow, each 50 times instead of 1 000; the simulator has no cycle
counter of its own, `run.sh` answers each read of `DWT->CYCCNT` with the
cycle count of the simulator. Those numbers are not the cycles of a real
core.

`DEVICE` is the folder of the CMSIS device headers of the STM32L4,
`FREERTOS` the folder of the FreeRTOS kernel (`tasks.c`, `include/`,
`portable/`), `IAR` the folder of the Embedded Workbench if not
`/c/iar/ewarm-9.70.1`, `OUT` the folder for what a run produces
(`$TEMP/microPlasma_bench`).

## Results

Measured in December 2026 on an STM32L4S5ZI with IAR EWARM 9.70.1 (`-Ohs`)
and the template configuration of the kernel. All values are cycles of the
core; the µs column is the mean.

### At a glance, 120 MHz

| | cycles | µs |
|---|---:|---:|
| `Yield()` to a task of the same priority | 142 | 1.18 |
| `Yield()` with no other task of the same priority ready | 29 | 0.24 |
| a semaphore waking a more urgent task | 441 | 3.68 |
| the same, both tasks using the FPU | 540 | 4.50 |
| a queue waking a more urgent task, the whole round until it waits again | 1207 | 10.06 |
| from the interrupt to the task its handler wakes | 517 | 4.31 |
| latency of an interrupt above the barrier, at most | 56 | 0.47 |
| latency of an interrupt below the barrier, mean | 58 | 0.48 |
| an `mP::lock` handed back to a more urgent task waiting for it | 210 | 1.75 |
| a semaphore released and taken, nobody waiting | 117 | 0.98 |
| a `uint32_t` through a queue, nobody waiting | 189 | 1.57 |
| `new`, 16, 128 or 1024 bytes | 82 | 0.68 |
| `delete`, any size | 45 | 0.38 |
| a tick, however many tasks wait | 79 | 0.66 |

The smallest program with the kernel, two tasks and a semaphore, is 8 KB of
code (see the end of the results).

### Reading the numbers

- **Minimum and maximum.** The minimum is the undisturbed case. The maximum
  has a tick in between: the tick runs as in operation.
- **120 against 80 MHz.** The primitives take the same cycles at both clocks:
  their code stays in the cache of the flash accelerator. A task switch, the
  way from an interrupt to its task and `select()` run through more code than
  the cache holds; a miss costs five wait states at 120 MHz and three at
  80 MHz. So these take more cycles at 120 MHz - and still less time.
- **From build to build.** With the kernel unchanged, a task switch through a
  primitive moves by up to about 100 cycles at 120 MHz from one build of the
  measurements to the next, the whole round of a wake by up to about 150:
  which lines the cache keeps depends on where the linker puts the code.
  Differences of that size are no finding there; what stays in the cache is
  exact to the cycle.
- **Inlining.** `mutexslim`, `mailbox`, `stack` and `flags` inline the part of
  an operation that does not wait into every call site and call the parts
  that wait and wake, so their numbers without a waiting task hold in any
  program. The other primitives leave it to the compiler, which inlines an
  operation or calls one shared copy of it depending on the program.
- **The barrier.** An interrupt more urgent than `mP_NVIC_HIGHEST_PRIORITY` is
  never held back by the kernel: its latency is 56 cycles at most at 120 MHz
  and 43 at 80 MHz while two tasks keep the kernel busy - between 44 and 63
  over the runs; what varies is how much of its handler the cache still
  holds. One below the barrier, at `mP_NVIC_LOWEST_PRIORITY`, waits for the
  core lock of the kernel only - the lock of an object it does not use does
  not mask it: 58 cycles on average and 370 at most at 120 MHz, 41 and 280 at
  80 MHz. Its maximum is the longest lock met during the run, not a bound.
  The period of the timer, 1 201 cycles, does not divide the tick: the
  interrupts meet every phase of what the kernel does once per tick.
- **Locks with a waiting task.** When a more urgent task asks for an
  `mP::lock` a less urgent one holds, the holder runs on in its place after
  188 cycles, and 210 cycles after `Unlock()` the waiting task runs on with
  the lock. A third task between them does not get in: the wait is the rest
  of the hold and those two. `mP::mutexslim` suspends the waiting task instead
  (457 cycles to the holder, 411 back) and lifts nobody, so a task between
  them computes first and the waiting task waits for it as well: 5203 cycles
  against 1054 with `lock`, the task between them computing 3 000 cycles and
  the holder holding 500.
- **The heap.** `new` takes 82 cycles for 16, 128 and 1024 bytes alike: it
  searches the free list from its front for the first block large enough and
  carves from its end, so its time depends on how many free blocks lie in
  front of that one, not on the size. `delete` takes 45: with the garbage
  collection of the template the block only goes into the garbage list, and
  the idle task gives it back. Only while that list is full does a `delete`
  give a block back itself, 153 cycles. Holes in front of the free block -
  static objects deleted at run time and the stacks of tasks that end leave
  them - make `new` walk past them: 343 cycles with 32 holes, about 8 for
  each. The tasks of these measurements end with their group, so they are
  created `SHORT_LIVED`: their stacks come from the dynamic end of the heap.
- **Independent of the load.** A task switch costs the same with 1 or 28
  priorities holding ready tasks: the scheduler finds the most urgent one
  with a single instruction. A tick costs the same with 1 or 32 waiting
  tasks: they are sorted by their timeout, and the tick looks at the first.
- **`Yield()`** with no other task of its priority ready returns after 29
  cycles, without a switch.
- **The FPU.** Tasks that use it make a switch dearer by 82 cycles at least
  and 99 on average at 120 MHz: the switch saves and restores its registers
  as well.
- **The whole round.** A queue that wakes a more urgent task costs 650 cycles
  until the woken task has the item, and 1207 until the send returns: by then
  the woken task has taken the item and waits again. Through a semaphore it
  is 441 and 942. A less urgent task is only made ready, no switch follows:
  300 cycles for a semaphore, 418 for a queue, 320 for flags.
- **Periodic wake-ups.** `DelayUntil()` and a timer with a period of one tick
  wake one tick apart on average, never more than 92 cycles off it.
- **`select()`** looks only at the sources whose bits are set: 907 cycles
  over 2 queues with the item in the first, 1200 over 8, at 120 MHz - about
  50 for each queue more. An empty queue before the one with the item adds
  about 13: 1292 cycles over 8 with the item in the last. Sending the item
  into a watched queue costs 451. A task waiting in `select()` has the item
  1560 cycles after the send over 2 queues, 1642 over 8; the whole round
  until it waits again is 2577 and 3037 cycles.

### Task switch

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `switch.yield` | 142 | 142 | 310 | 1.18 | 142 | 142 | 311 | 1.77 |
| `switch.yield_alone` | 29 | 29 | 76 | 0.24 | 30 | 30 | 54 | 0.38 |
| `switch.semaphore` | 441 | 441 | 620 | 3.67 | 373 | 373 | 503 | 4.66 |
| `switch.semaphore_fpu` | 523 | 540 | 772 | 4.50 | 441 | 466 | 630 | 5.83 |
| `switch.signal` | 493 | 493 | 690 | 4.11 | 394 | 394 | 524 | 4.92 |
| `switch.notify` | 365 | 369 | 560 | 3.08 | 310 | 310 | 431 | 3.88 |
| `switch.queue` | 633 | 650 | 846 | 5.42 | 506 | 511 | 641 | 6.39 |
| `switch.mailbox` | 558 | 559 | 780 | 4.66 | 440 | 442 | 573 | 5.53 |
| `switch.stack` | 540 | 541 | 757 | 4.51 | 432 | 435 | 587 | 5.44 |
| `switch.dynqueue` | 602 | 627 | 1298 | 5.22 | 489 | 506 | 869 | 6.33 |
| `switch.flags` | 512 | 513 | 689 | 4.28 | 415 | 416 | 542 | 5.20 |

### The whole round: a waiting task woken, the item taken, waiting again

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `cycle.semaphore` | 941 | 942 | 1169 | 7.85 | 788 | 789 | 937 | 9.86 |
| `cycle.semaphore_fpu` | 1160 | 1174 | 1668 | 9.78 | 935 | 958 | 1332 | 11.97 |
| `cycle.signal` | 1064 | 1065 | 1267 | 8.88 | 827 | 828 | 973 | 10.35 |
| `cycle.notify` | 909 | 935 | 1131 | 7.79 | 741 | 765 | 909 | 9.56 |
| `cycle.queue` | 1193 | 1207 | 1403 | 10.06 | 927 | 929 | 1060 | 11.61 |
| `cycle.mailbox` | 1182 | 1183 | 1404 | 9.86 | 912 | 915 | 1056 | 11.44 |
| `cycle.stack` | 1105 | 1171 | 1391 | 9.76 | 856 | 907 | 1058 | 11.34 |
| `cycle.dynqueue` | 1115 | 1145 | 1868 | 9.54 | 879 | 899 | 1421 | 11.24 |
| `cycle.flags` | 1142 | 1143 | 1328 | 9.53 | 893 | 894 | 1040 | 11.18 |

### Waking a less urgent task: no switch follows

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `ready.semaphore` | 300 | 300 | 300 | 2.50 | 229 | 229 | 229 | 2.86 |
| `ready.signal` | 272 | 272 | 272 | 2.27 | 194 | 194 | 194 | 2.42 |
| `ready.notify` | 249 | 249 | 249 | 2.08 | 186 | 186 | 186 | 2.33 |
| `ready.queue` | 418 | 418 | 418 | 3.48 | 307 | 307 | 307 | 3.84 |
| `ready.mailbox` | 360 | 360 | 360 | 3.00 | 257 | 257 | 257 | 3.21 |
| `ready.stack` | 352 | 352 | 352 | 2.93 | 256 | 256 | 256 | 3.20 |
| `ready.dynqueue` | 358 | 368 | 524 | 3.07 | 258 | 265 | 377 | 3.31 |
| `ready.flags` | 320 | 320 | 320 | 2.67 | 243 | 243 | 243 | 3.04 |

### Interrupts

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `irq.entry` | 24 | 24 | 52 | 0.20 | 24 | 24 | 42 | 0.30 |
| `irq.to_task` | 515 | 517 | 684 | 4.31 | 432 | 438 | 558 | 5.47 |
| `irq.above_barrier` | 28 | 39 | 56 | 0.33 | 26 | 33 | 43 | 0.41 |
| `irq.below_barrier` | 32 | 58 | 370 | 0.48 | 27 | 41 | 280 | 0.51 |

### Scheduling with more ready priorities

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `scaling.1_priority` | 120 | 120 | 277 | 1.00 | 120 | 120 | 277 | 1.50 |
| `scaling.2_priorities` | 120 | 120 | 277 | 1.00 | 117 | 120 | 277 | 1.50 |
| `scaling.8_priorities` | 119 | 120 | 189 | 1.00 | 120 | 120 | 173 | 1.50 |
| `scaling.28_priorities` | 120 | 120 | 189 | 1.00 | 120 | 120 | 279 | 1.50 |

### Cost of a tick

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `tick.0_waiting` | 75 | 75 | 163 | 0.62 | 75 | 75 | 117 | 0.94 |
| `tick.1_waiting` | 79 | 79 | 159 | 0.66 | 79 | 79 | 119 | 0.99 |
| `tick.8_waiting` | 79 | 79 | 159 | 0.66 | 79 | 79 | 119 | 0.99 |
| `tick.32_waiting` | 79 | 79 | 159 | 0.66 | 79 | 79 | 119 | 0.99 |

### Periodic wake-ups: interval in cycles

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `time.delayuntil` | 119945 | 119999 | 120035 | 999.99 | 79955 | 79999 | 80053 | 999.99 |
| `time.timer` | 119908 | 119999 | 120063 | 999.99 | 79934 | 79999 | 80063 | 999.99 |

### select()

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `select.send` | 451 | 451 | 626 | 3.76 | 336 | 336 | 467 | 4.20 |
| `select.2_first` | 906 | 907 | 1129 | 7.56 | 685 | 686 | 845 | 8.57 |
| `select.2_last` | 898 | 899 | 1097 | 7.49 | 693 | 694 | 839 | 8.68 |
| `select.4_first` | 988 | 989 | 1192 | 8.24 | 771 | 772 | 918 | 9.65 |
| `select.4_last` | 1024 | 1025 | 1237 | 8.54 | 801 | 802 | 958 | 10.03 |
| `select.8_first` | 1197 | 1200 | 1442 | 10.00 | 955 | 957 | 1109 | 11.96 |
| `select.8_last` | 1289 | 1292 | 1779 | 10.77 | 1041 | 1044 | 1513 | 13.05 |
| `select.wake_2` | 1549 | 1560 | 1724 | 13.00 | 1191 | 1195 | 1324 | 14.94 |
| `select.wake_8` | 1632 | 1642 | 1807 | 13.68 | 1272 | 1276 | 1405 | 15.95 |
| `select.cycle_2` | 2565 | 2577 | 2800 | 21.48 | 1956 | 1962 | 2122 | 24.52 |
| `select.cycle_8` | 3024 | 3037 | 3246 | 25.31 | 2340 | 2346 | 2496 | 29.32 |
| `select.8_stale` | 2479 | 2483 | 2778 | 20.69 | 2188 | 2192 | 2373 | 27.40 |
| `select.2_shared` | 704 | 705 | 923 | 5.88 | 538 | 539 | 704 | 6.74 |

### Locks with a waiting task

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `contention.lock_substitute` | 188 | 188 | 337 | 1.57 | 178 | 178 | 183 | 2.23 |
| `contention.lock_handoff` | 210 | 210 | 356 | 1.75 | 193 | 193 | 315 | 2.41 |
| `contention.lock_inversion` | 1054 | 1054 | 1148 | 8.78 | 1022 | 1023 | 1187 | 12.79 |
| `contention.mutexslim_block` | 457 | 457 | 667 | 3.81 | 371 | 371 | 490 | 4.64 |
| `contention.mutexslim_handoff` | 411 | 411 | 573 | 3.42 | 334 | 334 | 448 | 4.17 |
| `contention.mutexslim_inversion` | 5200 | 5203 | 5800 | 43.36 | 4896 | 4902 | 5321 | 61.27 |

### The heap: new and delete

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `heap.new_delete` | 220 | 220 | 371 | 1.83 | 220 | 220 | 332 | 2.75 |
| `heap.new_16` | 82 | 82 | 299 | 0.68 | 82 | 82 | 210 | 1.02 |
| `heap.delete_16` | 45 | 45 | 74 | 0.38 | 45 | 45 | 55 | 0.56 |
| `heap.new_128` | 82 | 82 | 148 | 0.68 | 82 | 82 | 211 | 1.02 |
| `heap.delete_128` | 45 | 45 | 200 | 0.38 | 45 | 45 | 55 | 0.56 |
| `heap.new_1024` | 82 | 82 | 148 | 0.68 | 82 | 82 | 199 | 1.02 |
| `heap.delete_1024` | 45 | 45 | 199 | 0.38 | 45 | 45 | 165 | 0.56 |
| `heap.delete_full` | 153 | 153 | 296 | 1.27 | 153 | 153 | 265 | 1.91 |
| `heap.new_holes` | 343 | 343 | 507 | 2.86 | 343 | 343 | 455 | 4.29 |

### Primitives and data transfer, without contention

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `semaphore.release_wait` | 117 | 117 | 291 | 0.97 | 117 | 117 | 247 | 1.46 |
| `lock.lock_unlock` | 62 | 62 | 114 | 0.52 | 62 | 62 | 78 | 0.78 |
| `mutex.retain_release` | 62 | 62 | 111 | 0.52 | 62 | 62 | 151 | 0.78 |
| `mutexslim.retain_release` | 68 | 68 | 155 | 0.57 | 68 | 68 | 155 | 0.85 |
| `rdwrlock.reader` | 82 | 82 | 169 | 0.68 | 82 | 82 | 169 | 1.02 |
| `rdwrlock.writer` | 129 | 129 | 239 | 1.07 | 129 | 129 | 216 | 1.61 |
| `flags.set_wait_reset` | 128 | 128 | 248 | 1.07 | 128 | 128 | 218 | 1.60 |
| `event.set_wait` | 85 | 85 | 187 | 0.71 | 85 | 85 | 212 | 1.06 |
| `integral.increment` | 93 | 93 | 259 | 0.78 | 93 | 93 | 180 | 1.16 |
| `countdown.decrement` | 58 | 58 | 100 | 0.48 | 58 | 58 | 145 | 0.72 |
| `signal.self_await` | 61 | 61 | 124 | 0.51 | 61 | 61 | 149 | 0.76 |
| `notify.self_clear` | 45 | 45 | 211 | 0.38 | 45 | 45 | 58 | 0.56 |
| `queue.u32_send_receive` | 189 | 189 | 376 | 1.57 | 189 | 189 | 319 | 2.36 |
| `queue.64b_send_receive` | 266 | 266 | 432 | 2.22 | 266 | 266 | 392 | 3.33 |
| `queue.string_move` | 402 | 403 | 667 | 3.36 | 403 | 404 | 572 | 5.05 |
| `mailbox.send_receive` | 112 | 112 | 278 | 0.93 | 112 | 112 | 239 | 1.40 |
| `stack.push_pop` | 123 | 123 | 289 | 1.02 | 123 | 123 | 249 | 1.54 |
| `dynqueue.send_receive` | 197 | 231 | 682 | 1.93 | 197 | 219 | 539 | 2.74 |
| `list.add_remove` | 151 | 151 | 264 | 1.26 | 151 | 151 | 281 | 1.89 |
| `mempool.malloc_free` | 194 | 194 | 360 | 1.62 | 194 | 194 | 320 | 2.42 |

### Sizes (configuration base)

| | bytes |
|---|---:|
| `size.handle` | 8 |
| `size.task` | 168 |
| `size.task_stack_min` | 512 |
| `size.timer` | 168 |
| `size.semaphore` | 60 |
| `size.lock` | 48 |
| `size.mutex` | 48 |
| `size.mutexslim` | 60 |
| `size.rdwrlock` | 64 |
| `size.flags` | 56 |
| `size.event` | 56 |
| `size.integral` | 56 |
| `size.countdown` | 56 |
| `size.queue` | 88 |
| `size.mailbox` | 72 |
| `size.stack` | 80 |
| `size.dynqueue` | 92 |
| `size.list` | 60 |
| `size.mempool` | 72 |

`size.handle` is what an object of the application holds: the pointer to its
control block and the one to its virtual functions. A task adds its stack to
its control block, at least `mP_MINIMUM_STACK_SIZE` words
(`size.task_stack_min`); a queue, a stack or a mailbox the room for its items.
With `mP_SUPPORT_SELECT` every control block grows by 4 bytes, but those of a
task, a timer, a lock and a mutex.

### The smallest program

[`minimal.cpp`](minimal.cpp): two tasks and a semaphore between them, the
template configuration, no `printf()`.

| | bytes |
|---|---:|
| code, start-up of the C library included | 8026 |
| constant data, the vector table (444) included | 802 |
| static data of the kernel and the program, besides the heap | 180 |
| the heap of the kernel, `mP_HEAP_SIZE` of the template: control blocks and stacks come from it | 81920 |

### The kernel from SRAM2

At 120 MHz a task switch through a primitive waits for the flash a good part
of its time: the cache of the accelerator holds 1 KB, and between two switches
an application usually runs more code than that. SRAM2 at `0x1000 0000` runs
through the ICode bus of the core without wait states. A trial build put the
context switch there - `PendSV_Handler`, `SVC_Handler`, `Scheduler()` - and
the functions of the core that are not inlined: `executeTick()`,
`suspendTask()`, `resumeTask()`, `resumeTasklist()`, `delayTask()`,
`delayTaskUntil()`, `delayObject()`, `insertByPriority()`,
`suspendresumeTask()`. Nothing else changed:

| difference in mean cycles | 120 MHz | 80 MHz |
|---|---:|---:|
| a semaphore waking a more urgent task | -117 | -45 |
| the same, both tasks using the FPU | -163 | -76 |
| from the interrupt to the task its handler wakes | -150 | -43 |
| a `uint32_t` through a queue, nobody waiting | +20 | +20 |
| a `mutexslim` taken and given, nobody waiting | +7 | +7 |
| `new` / `delete` | +35 | +35 |

The switches then cost the same at both clocks: no wait state is left in
them. Every call from the code of the application, which stays in flash, into
the functions in SRAM2 goes through a veneer of the linker, so each operation
without a switch costs a few cycles more; `operator new` and `delete` share a
section with `Scheduler()` and come along. Whether that pays depends on the
application, so the kernel does not do it by itself.

With IAR two things matter. The linker never copies what the start-up code
reaches through the vector table - it counts as needed for initialization -
so the handlers of the kernel must be entered in a vector table in RAM that
`VTOR` points to before `kernel::Run()`. The table in flash may hold a fault
handler in their place: none of them can happen earlier. And the functions
are chosen by their full names; a wildcard matches data as well and collides
with `readwrite`:

```
define region SRAM2 = mem:[from 0x10000000 to 0x1000FFFF];
initialize by copy { readwrite, symbol PendSV_Handler, symbol Scheduler,
                     symbol _ZN11microPlasma2mC9microCore11executeTickEv, ... };
place in SRAM2     { symbol PendSV_Handler, symbol Scheduler,
                     symbol _ZN11microPlasma2mC9microCore11executeTickEv, ... };
```

SRAM2 is mapped at `0x2003 0000` as well: the RAM region must leave that out.

## microPlasma and FreeRTOS

The same measurements against FreeRTOS V11.3.3: the same board and clocks,
the same compiler and switches, the same board file, counter and output
([`freertos/`](freertos/)). FreeRTOS is set for speed in
[`freertos/FreeRTOSConfig.h`](freertos/FreeRTOSConfig.h): no `configASSERT`,
no stack check, no trace, no hooks; the next task found with `CLZ`, 32
priorities, time slicing, a tick of 1 ms, the barrier at priority 8, heap_4
as large as the heap of microPlasma.

Each measurement calls what FreeRTOS has for it, with the same priorities
relative to each other. What FreeRTOS does not have is not built after: it
stays empty (—).

| microPlasma | FreeRTOS |
|---|---|
| `Yield()` | `taskYIELD()` |
| `semaphore` | counting semaphore, `xSemaphoreGive()` / `xSemaphoreTake()`; in the handler `xSemaphoreGiveFromISR()` and `portYIELD_FROM_ISR()` |
| signals | the bits of the task notification: `xTaskNotify( eSetBits )` / `xTaskNotifyWait()` |
| notification | `xTaskNotifyGive()` / `ulTaskNotifyTake()` |
| `mutex` | mutex |
| `mutexslim` | recursive mutex: a timeout as `mutexslim`, but priority inheritance as well |
| `lock` with a waiting task | mutex: FreeRTOS lifts the holder to the priority of the waiting task, as `lock` lets the holder run in its place |
| `mutexslim` with a waiting task | binary semaphore used as a lock: no inheritance, as `mutexslim` |
| `flags` | event group: set, wait, clear |
| `queue`, `mailbox` | queue; the mailbox a queue of length 1, written with `xQueueOverwrite()` |
| `new` / `delete` | `pvPortMalloc()` / `vPortFree()`, heap_4; `vPortFree()` gives the block back at once, FreeRTOS has no garbage list |
| `select()` | a queue set: `xQueueSelectFromSet()`, then the item from the queue it returns |
| `DelayUntil()`, timer | `xTaskDelayUntil()`, software timer |
| a tick: `ExecuteTick()` in the tickless configuration | the SysTick handler of FreeRTOS, timed from its start to its return: FreeRTOS has no call to count a tick from outside |
| `lock`, `rdwrlock`, `event`, `integral`, `countdown`, a moved `std::string`, `stack`, `dynqueue`, `list`, `mempool` | — |

What FreeRTOS makes different:

- **Priorities.** microPlasma counts 0 as the most urgent, FreeRTOS 31:
  priority p becomes 31 - p. FreeRTOS keeps its idle task on priority 0 of
  the 32, so the two tasks that keep the kernel busy during the latency
  measurements share their priority with it; the idle task of microPlasma has
  a priority of its own.
- **Tasks** are created in an `Initialize()` before `vTaskStartScheduler()`,
  the usual form in FreeRTOS; a member function is the body through a static
  bridge.
- **Queue sets** add to every send to a queue: only the image for the queue
  sets has them (`configUSE_QUEUE_SETS`), as only the image for `select()` has
  `mP_SUPPORT_SELECT`.
- **Software timers** run in one timer task of FreeRTOS, at the priority of
  the timer in the measurement of microPlasma.
- **The interrupt below the barrier** sits at priority 13 in both, an
  ordinary priority of the application in either kernel. microPlasma runs its
  own tick at 14, FreeRTOS at 15.

### At a glance, 120 MHz

Mean cycles:

| | microPlasma | FreeRTOS |
|---|---:|---:|
| `Yield()` to a task of the same priority | 142 | 119 |
| `Yield()` with no other task of the same priority ready | 29 | 117 |
| a semaphore waking a more urgent task | 441 | 595 |
| the same, both tasks using the FPU | 540 | 750 |
| a notification waking a more urgent task | 369 | 493 |
| a queue waking a more urgent task | 650 | 926 |
| the same, the whole round until it waits again | 1207 | 2166 |
| a queue waking a less urgent task, no switch | 418 | 540 |
| from the interrupt to the task its handler wakes | 517 | 531 |
| latency of an interrupt above the barrier, at most | 56 | 43 |
| latency of an interrupt below the barrier, mean | 58 | 83 |
| the same, at most | 370 | 409 |
| a lock handed back to a more urgent task waiting for it | 210 | 819 |
| its whole wait, a task between them computing | 1054 | 2920 |
| a semaphore released and taken, nobody waiting | 117 | 208 |
| a mutex taken and given, nobody waiting | 62 | 251 |
| a `uint32_t` through a queue, nobody waiting | 189 | 296 |
| `new` / `pvPortMalloc()`, 16 bytes | 82 | 189 |
| `delete` / `vPortFree()` | 45 | 164 |
| a tick | 79 | 76 |
| an item sent into a watched queue | 451 | 344 |
| taking it with `select()` / the queue set, 2 queues | 907 | 379 |
| the same, 8 queues, the item in the last | 1292 | 443 |
| a task waiting in `select()` / on the queue set woken, 2 queues | 1560 | 1220 |
| the same, 8 queues | 1642 | 1271 |
| the smallest program, code in bytes | 8026 | 7210 |
| the control block of a task, bytes | 168 | 76 |

### Reading the comparison

- **Waking a more urgent task** takes microPlasma 24 to 356 cycles less: 154
  through a semaphore, 276 through a queue, 356 through a mailbox. The whole
  round - the woken task takes the item and waits again - costs 942 cycles
  against 1787 through a semaphore, 1207 against 2166 through a queue, 1143
  against 1574 through flags and an event group. Waking a less urgent task,
  which switches nothing: 300 against 410 for a semaphore, 418 against 540
  for a queue.
- **`Yield()`** costs 142 cycles against 119 when it switches. The switch
  alone, marked as pending the way every primitive does it, takes 120
  cycles against 119, with 1 as with 28 priorities holding ready tasks
  (`scaling.*`); the rest is the work of `Yield()`: the call and the search
  for the successor. With no other task of its priority ready, microPlasma
  returns after 29 cycles; FreeRTOS goes through its whole switch, 117.
- **Without contention** microPlasma takes 1.5 to 4.7 times fewer cycles: a
  recursive mutex 68 against 322, a mutex 62 against 251, a notification to
  the own task 45 against 195, a queue 189 against 296.
- **A lock with a waiting task.** FreeRTOS lifts the holder of a mutex to the
  priority of the waiting task and lowers it again on giving: 1340 cycles
  until the holder runs, 819 back. microPlasma changes no priority, the
  holder runs in the place of the waiting task: 188 and 210. Both keep a task
  between them out, so the whole wait is 1054 cycles against 2920. Without
  inheritance - `mutexslim`, a binary semaphore in FreeRTOS - the task between
  them gets in first in both: 5203 against 6785.
- **The heap.** `new` takes 82 cycles against 189 for `pvPortMalloc()`, for
  each of the three sizes. `delete` takes 45 against 164 for `vPortFree()`,
  but it only puts the block into the garbage list; the idle task gives it
  back. While that list is full, `delete` gives a block back itself: 153
  cycles, still less than `vPortFree()`. With 32 holes in front of the free
  block: 343 against 523.
- **The same in both:** from the interrupt to its task (517 against 531 at
  120 MHz; at 80 MHz FreeRTOS is faster, 413 against 438), the latency above
  the barrier (both mask with `BASEPRI`, nothing above it is held back), the
  tick (independent of the waiting tasks in both), the switch with more ready
  priorities (both find the most urgent with `CLZ`), the periodic wake-ups.
- **Below the barrier** an interrupt waits in microPlasma 58 cycles on
  average and 370 at most, in FreeRTOS 83 and 409, at 120 MHz: microPlasma
  holds it back with its core lock only, FreeRTOS with every critical section.
  The maximum is the longest lock met during the run, not a bound.
- **`select()` and queue sets.** FreeRTOS is faster on both halves, and its
  queue set hardly costs more with more queues: the set is itself a queue of
  the handles of its queues that received an item, so taking from it costs
  the same however many queues it has. Every send pays for that with a second
  queue operation, the set has to be as long as all its queues together, and
  only queues and semaphores can be members. `select()` keeps one bit per
  source: every item sets it, and the waiter clears it only when it finds the
  source empty under the source's lock. It looks only where a bit is set:
  nothing gets lost, sources of different kinds and item types mix, and no
  length has to be planned. It asks one thing of the application - not to
  clear these bits itself - and a set bit can be a false alarm that costs a
  look. The price grows with the sources: about 50 cycles for each, and 13
  more for each empty one before the one with the item. With a task waiting,
  FreeRTOS is faster as well: the waiting task has the item after 1220
  cycles against 1560 over 2 queues, after 1271 against 1642 over 8; the
  whole round until it waits again is 2385 against 2577 and 2436 against
  3037.
- **Memory.** Some control blocks of FreeRTOS are smaller: a task 76 bytes
  against 168, an event group 24 against 56 for `flags`, a queue 72 against
  88; a handle is one pointer, in microPlasma two words. Every control block
  of microPlasma starts with the same 48 bytes: 8 of them are what C++ asks
  for - the pointer to the virtual functions and the count of the handles -,
  12 its own lock, 24 targeted masking and 4 the options it was created
  with. The 24 hold for `mP_NVIC_MAX_IxER` 0; with n banks they become
  8 + 8·n, and every control block changes by the difference. A task adds
  40 for the `std::function` of its body, with the library of IAR; libstdc++
  and libc++ take 16. A semaphore, a mutex and a recursive
  mutex are smaller all the same, 60, 48 and 60 bytes against 72: a list of
  waiting tasks costs microPlasma one pointer and FreeRTOS 20 bytes, and the
  semaphores and mutexes of FreeRTOS are queues with two such lists. A timer
  of microPlasma is a task with a stack of its own; a timer of FreeRTOS is 40
  bytes, and all of them run in one timer task. The smallest program with
  FreeRTOS has less code, 7210 bytes against 8026, and more static data, 900
  bytes against 180: FreeRTOS keeps a list of ready tasks for each of its 32
  priorities.
- **The cross-check** `irq.entry`, a bare handler without a kernel, should
  come out the same: 24 cycles against 27. Those 3 cycles are the margin of
  the comparison: apart from the kernel the two programs are alike, not the
  same.
- **At 80 MHz** the picture is the same (below).

### All measurements, 120 MHz

#### Task switch

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `switch.yield` | 142 | 142 | 310 | 1.18 | 119 | 119 | 169 | 0.99 |
| `switch.yield_alone` | 29 | 29 | 76 | 0.24 | 117 | 117 | 209 | 0.97 |
| `switch.semaphore` | 441 | 441 | 620 | 3.67 | 595 | 595 | 597 | 4.96 |
| `switch.semaphore_fpu` | 523 | 540 | 772 | 4.50 | 741 | 750 | 889 | 6.25 |
| `switch.signal` | 493 | 493 | 690 | 4.11 | 516 | 517 | 654 | 4.31 |
| `switch.notify` | 365 | 369 | 560 | 3.08 | 493 | 493 | 633 | 4.11 |
| `switch.queue` | 633 | 650 | 846 | 5.42 | 919 | 926 | 1068 | 7.72 |
| `switch.mailbox` | 558 | 559 | 780 | 4.66 | 914 | 915 | 1057 | 7.62 |
| `switch.stack` | 540 | 541 | 757 | 4.51 | — | — | — | — |
| `switch.dynqueue` | 602 | 627 | 1298 | 5.22 | — | — | — | — |
| `switch.flags` | 512 | 513 | 689 | 4.28 | 673 | 673 | 848 | 5.61 |

#### The whole round: a waiting task woken, the item taken, waiting again

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `cycle.semaphore` | 941 | 942 | 1169 | 7.85 | 1401 | 1787 | 1986 | 14.89 |
| `cycle.semaphore_fpu` | 1160 | 1174 | 1668 | 9.78 | 1624 | 2011 | 2229 | 16.76 |
| `cycle.signal` | 1064 | 1065 | 1267 | 8.88 | 1274 | 1275 | 1416 | 10.62 |
| `cycle.notify` | 909 | 935 | 1131 | 7.79 | 1218 | 1219 | 1760 | 10.16 |
| `cycle.queue` | 1193 | 1207 | 1403 | 10.06 | 2158 | 2166 | 2373 | 18.05 |
| `cycle.mailbox` | 1182 | 1183 | 1404 | 9.86 | 1776 | 2143 | 2325 | 17.86 |
| `cycle.stack` | 1105 | 1171 | 1391 | 9.76 | — | — | — | — |
| `cycle.dynqueue` | 1115 | 1145 | 1868 | 9.54 | — | — | — | — |
| `cycle.flags` | 1142 | 1143 | 1328 | 9.53 | 1572 | 1574 | 2000 | 13.12 |

#### Waking a less urgent task: no switch follows

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `ready.semaphore` | 300 | 300 | 300 | 2.50 | 410 | 410 | 410 | 3.42 |
| `ready.signal` | 272 | 272 | 272 | 2.27 | 336 | 336 | 336 | 2.80 |
| `ready.notify` | 249 | 249 | 249 | 2.08 | 336 | 336 | 336 | 2.80 |
| `ready.queue` | 418 | 418 | 418 | 3.48 | 533 | 540 | 541 | 4.50 |
| `ready.mailbox` | 360 | 360 | 360 | 3.00 | 538 | 538 | 538 | 4.48 |
| `ready.stack` | 352 | 352 | 352 | 2.93 | — | — | — | — |
| `ready.dynqueue` | 358 | 368 | 524 | 3.07 | — | — | — | — |
| `ready.flags` | 320 | 320 | 320 | 2.67 | 461 | 461 | 461 | 3.84 |

#### Interrupts

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `irq.entry` | 24 | 24 | 52 | 0.20 | 27 | 27 | 50 | 0.23 |
| `irq.to_task` | 515 | 517 | 684 | 4.31 | 529 | 531 | 675 | 4.42 |
| `irq.above_barrier` | 28 | 39 | 56 | 0.33 | 22 | 35 | 43 | 0.29 |
| `irq.below_barrier` | 32 | 58 | 370 | 0.48 | 33 | 83 | 409 | 0.69 |

#### Scheduling with more ready priorities

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `scaling.1_priority` | 120 | 120 | 277 | 1.00 | 119 | 119 | 303 | 0.99 |
| `scaling.2_priorities` | 120 | 120 | 277 | 1.00 | 119 | 119 | 271 | 0.99 |
| `scaling.8_priorities` | 119 | 120 | 189 | 1.00 | 119 | 119 | 271 | 0.99 |
| `scaling.28_priorities` | 120 | 120 | 189 | 1.00 | 119 | 119 | 271 | 0.99 |

#### Cost of a tick

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `tick.0_waiting` | 75 | 75 | 163 | 0.62 | 76 | 76 | 153 | 0.63 |
| `tick.1_waiting` | 79 | 79 | 159 | 0.66 | 76 | 76 | 129 | 0.63 |
| `tick.8_waiting` | 79 | 79 | 159 | 0.66 | 76 | 76 | 129 | 0.63 |
| `tick.32_waiting` | 79 | 79 | 159 | 0.66 | 76 | 76 | 129 | 0.63 |

#### Periodic wake-ups: interval in cycles

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `time.delayuntil` | 119945 | 119999 | 120035 | 999.99 | 119909 | 119999 | 120003 | 999.99 |
| `time.timer` | 119908 | 119999 | 120063 | 999.99 | 119871 | 119999 | 120051 | 999.99 |

#### select()

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `select.send` | 451 | 451 | 626 | 3.76 | 339 | 344 | 509 | 2.87 |
| `select.2_first` | 906 | 907 | 1129 | 7.56 | 377 | 379 | 613 | 3.16 |
| `select.2_last` | 898 | 899 | 1097 | 7.49 | 390 | 392 | 625 | 3.27 |
| `select.4_first` | 988 | 989 | 1192 | 8.24 | 413 | 415 | 569 | 3.46 |
| `select.4_last` | 1024 | 1025 | 1237 | 8.54 | 419 | 421 | 575 | 3.51 |
| `select.8_first` | 1197 | 1200 | 1442 | 10.00 | 413 | 415 | 565 | 3.46 |
| `select.8_last` | 1289 | 1292 | 1779 | 10.77 | 440 | 443 | 682 | 3.69 |
| `select.wake_2` | 1549 | 1560 | 1724 | 13.00 | 1215 | 1220 | 1370 | 10.17 |
| `select.wake_8` | 1632 | 1642 | 1807 | 13.68 | 1266 | 1271 | 1428 | 10.59 |
| `select.cycle_2` | 2565 | 2577 | 2800 | 21.48 | 2379 | 2385 | 2538 | 19.88 |
| `select.cycle_8` | 3024 | 3037 | 3246 | 25.31 | 2430 | 2436 | 2638 | 20.30 |
| `select.8_stale` | 2479 | 2483 | 2778 | 20.69 | — | — | — | — |
| `select.2_shared` | 704 | 705 | 923 | 5.88 | — | — | — | — |

#### Locks with a waiting task

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `contention.lock_substitute` | 188 | 188 | 337 | 1.57 | 1336 | 1340 | 1525 | 11.17 |
| `contention.lock_handoff` | 210 | 210 | 356 | 1.75 | 818 | 819 | 963 | 6.83 |
| `contention.lock_inversion` | 1054 | 1054 | 1148 | 8.78 | 2917 | 2920 | 3109 | 24.33 |
| `contention.mutexslim_block` | 457 | 457 | 667 | 3.81 | 1088 | 1089 | 1302 | 9.07 |
| `contention.mutexslim_handoff` | 411 | 411 | 573 | 3.42 | 551 | 552 | 741 | 4.60 |
| `contention.mutexslim_inversion` | 5200 | 5203 | 5800 | 43.36 | 6358 | 6785 | 7014 | 56.54 |

#### The heap: new and delete

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `heap.new_delete` | 220 | 220 | 371 | 1.83 | 346 | 346 | 528 | 2.88 |
| `heap.new_16` | 82 | 82 | 299 | 0.68 | 189 | 189 | 399 | 1.57 |
| `heap.delete_16` | 45 | 45 | 74 | 0.38 | 164 | 164 | 346 | 1.37 |
| `heap.new_128` | 82 | 82 | 148 | 0.68 | 189 | 189 | 420 | 1.57 |
| `heap.delete_128` | 45 | 45 | 200 | 0.38 | 164 | 164 | 303 | 1.37 |
| `heap.new_1024` | 82 | 82 | 148 | 0.68 | 189 | 189 | 366 | 1.57 |
| `heap.delete_1024` | 45 | 45 | 199 | 0.38 | 164 | 164 | 325 | 1.37 |
| `heap.delete_full` | 153 | 153 | 296 | 1.27 | — | — | — | — |
| `heap.new_holes` | 343 | 343 | 507 | 2.86 | 523 | 523 | 694 | 4.36 |

#### Primitives and data transfer, without contention

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `semaphore.release_wait` | 117 | 117 | 291 | 0.97 | 208 | 208 | 370 | 1.73 |
| `lock.lock_unlock` | 62 | 62 | 114 | 0.52 | — | — | — | — |
| `mutex.retain_release` | 62 | 62 | 111 | 0.52 | 251 | 251 | 396 | 2.09 |
| `mutexslim.retain_release` | 68 | 68 | 155 | 0.57 | 322 | 322 | 586 | 2.68 |
| `rdwrlock.reader` | 82 | 82 | 169 | 0.68 | — | — | — | — |
| `rdwrlock.writer` | 129 | 129 | 239 | 1.07 | — | — | — | — |
| `flags.set_wait_reset` | 128 | 128 | 248 | 1.07 | 342 | 342 | 506 | 2.85 |
| `event.set_wait` | 85 | 85 | 187 | 0.71 | — | — | — | — |
| `integral.increment` | 93 | 93 | 259 | 0.78 | — | — | — | — |
| `countdown.decrement` | 58 | 58 | 100 | 0.48 | — | — | — | — |
| `signal.self_await` | 61 | 61 | 124 | 0.51 | 207 | 207 | 349 | 1.73 |
| `notify.self_clear` | 45 | 45 | 211 | 0.38 | 195 | 195 | 284 | 1.62 |
| `queue.u32_send_receive` | 189 | 189 | 376 | 1.57 | 295 | 296 | 572 | 2.47 |
| `queue.64b_send_receive` | 266 | 266 | 432 | 2.22 | 404 | 404 | 538 | 3.37 |
| `queue.string_move` | 402 | 403 | 667 | 3.36 | — | — | — | — |
| `mailbox.send_receive` | 112 | 112 | 278 | 0.93 | 308 | 308 | 438 | 2.57 |
| `stack.push_pop` | 123 | 123 | 289 | 1.02 | — | — | — | — |
| `dynqueue.send_receive` | 197 | 231 | 682 | 1.93 | — | — | — | — |
| `list.add_remove` | 151 | 151 | 264 | 1.26 | — | — | — | — |
| `mempool.malloc_free` | 194 | 194 | 360 | 1.62 | — | — | — | — |

#### Sizes (configuration base)

| | microPlasma | FreeRTOS |
|---|---:|---:|
| `size.handle` | 8 | 4 |
| `size.task` | 168 | 76 |
| `size.task_stack_min` | 512 | 512 |
| `size.timer` | 168 | 40 |
| `size.semaphore` | 60 | 72 |
| `size.lock` | 48 | — |
| `size.mutex` | 48 | 72 |
| `size.mutexslim` | 60 | 72 |
| `size.rdwrlock` | 64 | — |
| `size.flags` | 56 | 24 |
| `size.event` | 56 | — |
| `size.integral` | 56 | — |
| `size.countdown` | 56 | — |
| `size.queue` | 88 | 72 |
| `size.mailbox` | 72 | 72 |
| `size.stack` | 80 | — |
| `size.dynqueue` | 92 | — |
| `size.list` | 60 | — |
| `size.mempool` | 72 | — |

#### The smallest program

[`freertos/minimal.cpp`](freertos/minimal.cpp) against
[`minimal.cpp`](minimal.cpp): two tasks and a semaphore between them, the
configuration of the measurements, no `printf()`. FreeRTOS brings its timer
task along, as its software timers are switched on.

| bytes | microPlasma | FreeRTOS |
|---|---:|---:|
| code, start-up of the C library included | 8026 | 7210 |
| constant data, the vector table (444) included | 802 | 494 |
| static data of the kernel and the program, besides the heap | 180 | 900 |
| the heap of the kernel | 81920 | 81920 |

<details>
<summary>All measurements, 80 MHz</summary>

#### Task switch

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `switch.yield` | 142 | 142 | 311 | 1.77 | 119 | 119 | 270 | 1.49 |
| `switch.yield_alone` | 30 | 30 | 54 | 0.38 | 117 | 117 | 226 | 1.46 |
| `switch.semaphore` | 373 | 373 | 503 | 4.66 | 468 | 468 | 603 | 5.85 |
| `switch.semaphore_fpu` | 441 | 466 | 630 | 5.83 | 565 | 584 | 689 | 7.30 |
| `switch.signal` | 394 | 394 | 524 | 4.92 | 420 | 424 | 535 | 5.30 |
| `switch.notify` | 310 | 310 | 431 | 3.88 | 402 | 407 | 531 | 5.09 |
| `switch.queue` | 506 | 511 | 641 | 6.39 | 670 | 675 | 789 | 8.44 |
| `switch.mailbox` | 440 | 442 | 573 | 5.53 | 678 | 678 | 791 | 8.47 |
| `switch.stack` | 432 | 435 | 587 | 5.44 | — | — | — | — |
| `switch.dynqueue` | 489 | 506 | 869 | 6.33 | — | — | — | — |
| `switch.flags` | 415 | 416 | 542 | 5.20 | 494 | 500 | 641 | 6.25 |

#### The whole round: a waiting task woken, the item taken, waiting again

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `cycle.semaphore` | 788 | 789 | 937 | 9.86 | 1071 | 1400 | 1563 | 17.50 |
| `cycle.semaphore_fpu` | 935 | 958 | 1332 | 11.97 | 1269 | 1592 | 1755 | 19.90 |
| `cycle.signal` | 827 | 828 | 973 | 10.35 | 997 | 1002 | 1137 | 12.53 |
| `cycle.notify` | 741 | 765 | 909 | 9.56 | 956 | 962 | 1382 | 12.03 |
| `cycle.queue` | 927 | 929 | 1060 | 11.61 | 1624 | 1630 | 1787 | 20.38 |
| `cycle.mailbox` | 912 | 915 | 1056 | 11.44 | 1309 | 1626 | 1778 | 20.32 |
| `cycle.stack` | 856 | 907 | 1058 | 11.34 | — | — | — | — |
| `cycle.dynqueue` | 879 | 899 | 1421 | 11.24 | — | — | — | — |
| `cycle.flags` | 893 | 894 | 1040 | 11.18 | 1169 | 1177 | 1531 | 14.71 |

#### Waking a less urgent task: no switch follows

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `ready.semaphore` | 229 | 229 | 229 | 2.86 | 300 | 300 | 300 | 3.75 |
| `ready.signal` | 194 | 194 | 194 | 2.42 | 249 | 249 | 249 | 3.11 |
| `ready.notify` | 186 | 186 | 186 | 2.33 | 247 | 247 | 247 | 3.09 |
| `ready.queue` | 307 | 307 | 307 | 3.84 | 375 | 381 | 382 | 4.76 |
| `ready.mailbox` | 257 | 257 | 257 | 3.21 | 381 | 381 | 381 | 4.76 |
| `ready.stack` | 256 | 256 | 256 | 3.20 | — | — | — | — |
| `ready.dynqueue` | 258 | 265 | 377 | 3.31 | — | — | — | — |
| `ready.flags` | 243 | 243 | 243 | 3.04 | 334 | 334 | 334 | 4.17 |

#### Interrupts

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `irq.entry` | 24 | 24 | 42 | 0.30 | 27 | 27 | 40 | 0.34 |
| `irq.to_task` | 432 | 438 | 558 | 5.47 | 413 | 413 | 523 | 5.16 |
| `irq.above_barrier` | 26 | 33 | 43 | 0.41 | 22 | 27 | 33 | 0.34 |
| `irq.below_barrier` | 27 | 41 | 280 | 0.51 | 26 | 63 | 307 | 0.79 |

#### Scheduling with more ready priorities

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `scaling.1_priority` | 120 | 120 | 277 | 1.50 | 118 | 119 | 285 | 1.49 |
| `scaling.2_priorities` | 117 | 120 | 277 | 1.50 | 119 | 119 | 270 | 1.49 |
| `scaling.8_priorities` | 120 | 120 | 173 | 1.50 | 119 | 119 | 282 | 1.49 |
| `scaling.28_priorities` | 120 | 120 | 279 | 1.50 | 119 | 119 | 282 | 1.49 |

#### Cost of a tick

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `tick.0_waiting` | 75 | 75 | 117 | 0.94 | 76 | 76 | 117 | 0.95 |
| `tick.1_waiting` | 79 | 79 | 119 | 0.99 | 76 | 76 | 103 | 0.95 |
| `tick.8_waiting` | 79 | 79 | 119 | 0.99 | 76 | 76 | 106 | 0.95 |
| `tick.32_waiting` | 79 | 79 | 119 | 0.99 | 76 | 76 | 106 | 0.95 |

#### Periodic wake-ups: interval in cycles

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `time.delayuntil` | 79955 | 79999 | 80053 | 999.99 | 79969 | 79999 | 80000 | 999.99 |
| `time.timer` | 79934 | 79999 | 80063 | 999.99 | 79940 | 79999 | 80062 | 999.99 |

#### select()

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `select.send` | 336 | 336 | 467 | 4.20 | 293 | 296 | 425 | 3.70 |
| `select.2_first` | 685 | 686 | 845 | 8.57 | 336 | 336 | 454 | 4.20 |
| `select.2_last` | 693 | 694 | 839 | 8.68 | 343 | 343 | 457 | 4.29 |
| `select.4_first` | 771 | 772 | 918 | 9.65 | 356 | 356 | 509 | 4.45 |
| `select.4_last` | 801 | 802 | 958 | 10.03 | 360 | 360 | 479 | 4.50 |
| `select.8_first` | 955 | 957 | 1109 | 11.96 | 356 | 356 | 471 | 4.45 |
| `select.8_last` | 1041 | 1044 | 1513 | 13.05 | 381 | 381 | 495 | 4.76 |
| `select.wake_2` | 1191 | 1195 | 1324 | 14.94 | 938 | 940 | 1054 | 11.75 |
| `select.wake_8` | 1272 | 1276 | 1405 | 15.95 | 977 | 979 | 1090 | 12.24 |
| `select.cycle_2` | 1956 | 1962 | 2122 | 24.52 | 1860 | 1863 | 2014 | 23.29 |
| `select.cycle_8` | 2340 | 2346 | 2496 | 29.32 | 1899 | 1903 | 2059 | 23.79 |
| `select.8_stale` | 2188 | 2192 | 2373 | 27.40 | — | — | — | — |
| `select.2_shared` | 538 | 539 | 704 | 6.74 | — | — | — | — |

#### Locks with a waiting task

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `contention.lock_substitute` | 178 | 178 | 183 | 2.23 | 1051 | 1053 | 1205 | 13.16 |
| `contention.lock_handoff` | 193 | 193 | 315 | 2.41 | 621 | 621 | 734 | 7.76 |
| `contention.lock_inversion` | 1022 | 1023 | 1187 | 12.79 | 2415 | 2418 | 2565 | 30.23 |
| `contention.mutexslim_block` | 371 | 371 | 490 | 4.64 | 862 | 866 | 1019 | 10.82 |
| `contention.mutexslim_handoff` | 334 | 334 | 448 | 4.17 | 442 | 442 | 552 | 5.53 |
| `contention.mutexslim_inversion` | 4896 | 4902 | 5321 | 61.27 | 5786 | 6126 | 6286 | 76.58 |

#### The heap: new and delete

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `heap.new_delete` | 220 | 220 | 332 | 2.75 | 347 | 347 | 497 | 4.34 |
| `heap.new_16` | 82 | 82 | 210 | 1.02 | 189 | 189 | 307 | 2.36 |
| `heap.delete_16` | 45 | 45 | 55 | 0.56 | 165 | 165 | 277 | 2.06 |
| `heap.new_128` | 82 | 82 | 211 | 1.02 | 189 | 189 | 301 | 2.36 |
| `heap.delete_128` | 45 | 45 | 55 | 0.56 | 165 | 165 | 280 | 2.06 |
| `heap.new_1024` | 82 | 82 | 199 | 1.02 | 189 | 189 | 301 | 2.36 |
| `heap.delete_1024` | 45 | 45 | 165 | 0.56 | 165 | 165 | 177 | 2.06 |
| `heap.delete_full` | 153 | 153 | 265 | 1.91 | — | — | — | — |
| `heap.new_holes` | 343 | 343 | 455 | 4.29 | 523 | 524 | 661 | 6.55 |

#### Primitives and data transfer, without contention

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `semaphore.release_wait` | 117 | 117 | 247 | 1.46 | 208 | 208 | 331 | 2.60 |
| `lock.lock_unlock` | 62 | 62 | 78 | 0.78 | — | — | — | — |
| `mutex.retain_release` | 62 | 62 | 151 | 0.78 | 251 | 251 | 392 | 3.14 |
| `mutexslim.retain_release` | 68 | 68 | 155 | 0.85 | 322 | 322 | 475 | 4.03 |
| `rdwrlock.reader` | 82 | 82 | 169 | 1.02 | — | — | — | — |
| `rdwrlock.writer` | 129 | 129 | 216 | 1.61 | — | — | — | — |
| `flags.set_wait_reset` | 128 | 128 | 218 | 1.60 | 342 | 342 | 494 | 4.28 |
| `event.set_wait` | 85 | 85 | 212 | 1.06 | — | — | — | — |
| `integral.increment` | 93 | 93 | 180 | 1.16 | — | — | — | — |
| `countdown.decrement` | 58 | 58 | 145 | 0.72 | — | — | — | — |
| `signal.self_await` | 61 | 61 | 149 | 0.76 | 207 | 207 | 319 | 2.59 |
| `notify.self_clear` | 45 | 45 | 58 | 0.56 | 195 | 195 | 289 | 2.44 |
| `queue.u32_send_receive` | 189 | 189 | 319 | 2.36 | 295 | 295 | 434 | 3.69 |
| `queue.64b_send_receive` | 266 | 266 | 392 | 3.33 | 404 | 404 | 536 | 5.05 |
| `queue.string_move` | 403 | 404 | 572 | 5.05 | — | — | — | — |
| `mailbox.send_receive` | 112 | 112 | 239 | 1.40 | 308 | 308 | 441 | 3.85 |
| `stack.push_pop` | 123 | 123 | 249 | 1.54 | — | — | — | — |
| `dynqueue.send_receive` | 197 | 219 | 539 | 2.74 | — | — | — | — |
| `list.add_remove` | 151 | 151 | 281 | 1.89 | — | — | — | — |
| `mempool.malloc_free` | 194 | 194 | 320 | 2.42 | — | — | — | — |

</details>
