# microPlasma examples

One topic per file, each a complete program with its own `main()`. Every
example states what it shows, checks it with `expect()` lines that say in words
what holds at that point, and ends with `END ok`. All of them run in the C-SPY
simulator of IAR Embedded Workbench for Arm; none needs a board.

The column *Form* says how an example writes its tasks - see
[Two ways to write a task](#two-ways-to-write-a-task) below: *plain* at file
scope, *class* as members of a class made in its constructor, *Initialize()*
as members set up later.

| No | File | Form | Shows |
|---|---|---|---|
| 01 | `01_first_tasks.cpp` | plain | two tasks, priorities, `Delay()`, who runs when |
| 02 | `02_task_forms.cpp` | all three | `arg_p`, `TASK_SUSPENDED`, `TASK_LAUNCH`, `task::Run()` / `Delete()`, lambdas with captures, joining with `Wait()`, `Completed()`, a task in a class: made in the constructor or in `Initialize()` |
| 03 | `03_queue_objects.cpp` | plain | a queue of `std::string` and of `std::unique_ptr`: objects, not bytes |
| 04 | `04_queue_families.cpp` | plain | `SendToFront`, `Overwrite`, `OverwriteToFront`, the `Bulk` forms, `INVALID` |
| 05 | `05_queue_of_queues.cpp` | class | a request carries the queue for its answer |
| 06 | `06_mailbox_latest.cpp` | plain | a mailbox where the latest value wins |
| 07 | `07_stack.cpp` | plain | LIFO, separate wait lists for push and pop |
| 08 | `08_dynqueue.cpp` | plain | a queue that grows from the heap, `MAX_SIZE` |
| 09 | `09_list.cpp` | plain | an intrusive list: peeking and taking, waking every waiter |
| 10 | `10_mempool.cpp` | plain | a private heap whose `malloc()` waits |
| 11 | `11_isr_semaphore.cpp` | class | an interrupt hands events to a task: `FromISR`, `RegisterIRQn()`, the handler calls into a driver class |
| 12 | `12_isr_two_priorities.cpp` | class | two interrupts of different priority on one object: `EnableCoreLock()`, a critical section by hand |
| 13 | `13_flags.cpp` | plain | waiting on bit patterns, waiting for bits to clear, a rendezvous |
| 14 | `14_event.cpp` | plain | manual reset, auto reset, `Pulse()` |
| 15 | `15_semaphore.cpp` | plain | the upper limit, peeking, `Release( n )` by priority, `Reset()` |
| 16 | `16_locks.cpp` | plain | priority inheritance, `lock` against `mutex`, `mutexslim` with a timeout |
| 17 | `17_rdwrlock.cpp` | plain | many readers, one writer, the upgrade |
| 18 | `18_timers.cpp` | class | periodic, one shot, `START_EXPIRED`, a callback that waits, `StopSelf()`, callbacks as member functions |
| 19 | `19_values.cpp` | plain | `integral` and `countdown` |
| 20 | `20_signals_notifications.cpp` | class | the signals and the notification counter of a task, reached through the methods of its class |
| 21 | `21_abort_suspend.cpp` | class | `Abort()`, `Aborted()`, `DeferAbort()` / `RestoreAbort()`, `Suspend()` / `Resume()` |
| 22 | `22_timeouts_results.cpp` | plain | `NONE`, `INFINITE`, ticks; every result once |
| 23 | `23_heap.cpp` | plain | static and dynamic part, garbage collection, `AddHeapMemory()`, an allocator policy |
| 24 | `24_handle_lifetime.cpp` | plain | handles are references; the last one decides; `Dispose()` |
| 25 | `25_periodic.cpp` | class | `DelayUntil()`: a period without drift |
| 26 | `26_time_slicing.cpp` | plain | time slices between tasks of one priority |
| 27 | `27_tickless.cpp` | plain | tickless mode, ticks from the idle hook |
| 28 | `28_monitor.cpp` | class | noticing a task that hangs |
| 29 | `29_application.cpp` | Initialize() | the frame of a firmware: one class owns the tasks, sets them up after the settings are read, shuts them down in order |

Waiting on several objects at once, `mP::select`, has its examples in
[`../doc/select_examples.cpp`](../doc/select_examples.cpp); the user manual
refers to them by number.

An example that needs a configuration switch names it in its head, in the line
`config:`. Everything else is the template configuration
`cfg/microPlasma_cfg.hpp` as it is.

## Two ways to write a task

**At file scope** - `mP::task name( worker, priority, stackSize );` - is the
shortest form. It suits a small program, and most examples use it, so that
their topic stays in front.

**As a member of a class**, the task lives with what it works on: the class
owns its task, its queues and its state, and the rest of the program reaches
the task only through the methods of the class. The worker is a member
function, called from a lambda that captures `this`:

```cpp
class CSampler
{
    public:
        CSampler():
            _task( [this]( mP::task *, void * ) { sample(); }, PRIORITY, STACK )
        {
        }

    private:
        void sample();

        uint32_t _beats[5] = {};
        mP::task _task;                 // the task member last
};

CSampler sampler;                       // its task exists before main()
```

The task can be made right in the constructor. microPlasma sets itself up
before `main()` (user manual, §3.10), so the constructor of a global object
may create tasks, queues and every other object; none of the tasks runs
before `mP::kernel::Run()`. Members are constructed in the order of their
declaration, and the worker uses the others: declare the task members last.
That matters most for an object made while the system runs, inside a task:
there a task more urgent than the creating one starts in the constructor at
once.

The other form declares the task without a worker and sets it up later with
`operator ()`, which takes the arguments of the constructor - in an
`Initialize()` that `main()` calls before `mP::kernel::Run()`:

```cpp
void CApplication::Initialize()
{
    _settings = readSettings();

    _taskSensor( [this]( mP::task *task_p, void *arg_p ) { taskSensor( task_p, arg_p ); },
                 app::sensor::PRIORITY,
                 app::sensor::STACK_DEPTH );
    _taskSensor.Name( "Sensor" );
}

static CApplication theApp;

int main()
{
    theApp.Initialize();
    mP::kernel::Run();
}
```

So `main()` decides when the tasks come into being - after the hardware is
set up, or, as in example 29, after the settings are read that choose the
period of a task and whether it exists at all.

## Running them in the simulator

From a Git Bash:

```bash
DEVICE=<folder of stm32l4xx.h> bash examples/sim/run.sh          # all of them
DEVICE=<folder of stm32l4xx.h> bash examples/sim/run.sh 03 11    # only these
```

`DEVICE` is the folder of the CMSIS device headers of the STM32L4 -
STM32CubeL4 has them in `Drivers/CMSIS/Device/ST/STM32L4xx/Include`. `IAR`
names the folder of the Embedded Workbench if it is not `/c/iar/ewarm-9.70.1`,
`OUT` the folder for what a run produces, by default
`$TEMP/microPlasma_examples`; nothing is written beside the sources. Each
example is built for a Cortex-M4 with FPU (`-Ohs`, warnings as errors) and run
in the simulator for an STM32L4R5ZI; one line per example says `ok` and the
simulated cycles, or what went wrong. `doc/select_examples.cpp` is compiled
as well. With `CORE=M3` or `CORE=M7` all of it is built and run for that core
instead, and the configuration sets `mP_CORTEX_Mx` to match.

## What `sim/` is for

The simulator differs from a Cortex-M in a few places, and the files in `sim/`
make up for them. None of this is needed on hardware.

- **Interrupts only on order.** The simulator raises an interrupt only when a
  C-SPY macro orders it - not when software sets a pending bit, and the
  SysTick does not count on its own. `sim.mac` watches the program write
  `SysTick->CTRL` and the NVIC and orders the tick (every 10 000 cycles) and
  the two interrupts of the examples, EXTI0 and EXTI1, exactly while they are
  enabled.
- **The NVIC enable registers are plain memory.** A write to `ISER0` replaces
  instead of adding, `ICER0` clears nothing. `sim.mac` keeps the enable bits
  itself and writes them back, so that both registers read as on hardware.
- **`MSR BASEPRI_MAX` does nothing.** Every lock of the kernel raises
  `BASEPRI` with it. `basepri_max.py` puts a breakpoint on each such
  instruction of the image whose macro does what the instruction does on
  hardware, and never stops.
- **An exception return through `POP.W {..., PC}` lands on the wrong stack.**
  A compiled handler that uses R8 to R11 ends that way - the SysTick handler of
  the kernel among them. `entries.s` calls each handler with `BL` and returns
  from the exception with the 16-bit `POP` instead.

`vectors.c` is the vector table of the simulated device, `platform.cpp` what a
board would bring (the clock value, `SystemInit()`, a fault handler),
`sim.icf` the memory of the image, `mkcfg.py` the copy of the configuration
with the switches of an example.

## On hardware

An example runs on a board unchanged, with the startup code, the clock setup
and the vector table of the board in place of `sim/`: the vector table names
`SysTick_Handler`, `PendSV_Handler`, `SVC_Handler` and the interrupt handlers
directly. `printf()` goes to the Terminal I/O of C-SPY through the debugger.
Only what raises EXTI0 and EXTI1 in examples 11 and 12 is the simulator's;
on a board it would be the pins of these lines.
