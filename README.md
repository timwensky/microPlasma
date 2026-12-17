# microPlasma

**A C++ real-time kernel for ARM Cortex-M3, M4 and M7.**

Not a C kernel with a C++ wrapper — a kernel written in C++ from the first line,
so that the language you write your application in is the language the kernel
speaks too.

```cpp
mP::queue<std::string>          log( 8 );
mP::queue< mP::queue<int> >     channels( 4 );   // a queue of queues, unremarkable
```

Version 2.1.0 · MIT licence · [User manual](doc/microPlasma_UserManual.pdf) · [microplasma.io](https://microplasma.io)

---

## Why it exists

The requirement was to write an embedded project in C++. Every common RTOS is
written in C, and that decision reaches all the way up into the application:
what travels through a queue is a fixed-size blob of bytes. You cannot send a
`std::string`. You cannot send an object that owns anything. You spend your time
marshalling C++ into C and back.

microPlasma was written so that practically nothing is withheld. The payload of
a queue, a mailbox, a stack or a mempool is an **object**: constructors,
destructors and move semantics all run. A queue of queues is not a special case,
it is an ordinary instantiation.

The second requirement was that this must not cost speed. The kernel is
optimised aggressively — the object lock is a `BASEPRI` write, the scheduler
picks the next task with a single `__CLZ`, and the accessors that make up most
of the API are force-inlined and leave no call behind.

## Who it is for

This kernel assumes you know what you are doing. There are almost no safety
checks: parameters are not validated, pointers are not tested, ranges are not
clamped. That is deliberate, and it follows from what an embedded system can
actually do about an error. A device with no user and no console cannot act on
an error code — so microPlasma prefers a crash, which a watchdog catches and a
debugger explains, over a return value nobody reads.

If you want a kernel that holds your hand, this one might not be the right one
for you. If you want one that gets out of the way, read on.

## What you get

| | |
|---|---|
| **Tasks** | 32 priorities, preemptive, optional time slicing, `std::function` workers so a lambda with captures is a task body |
| **Timers** | timers *are* tasks — own stack, own priority, and a callback that may block |
| **Mutual exclusion** | `lock` (priority inheritance by substitution, no timeout), `mutex`, `mutexslim`, `rdwrlock` |
| **Interrupts** | the lock of an object masks only the interrupts registered on it; every other interrupt of the application waits at most for the short core lock of the kernel |
| **Signalling** | `event`, `flags` (32 bits, wait on a pattern), `semaphore`, plus per-task signals and notifications |
| **Data transfer** | `queue`, `dynqueue`, `stack`, `mailbox`, `list`, `mempool` — all object-aware |
| **Values** | `integral<T>` and `countdown` — primitives you can wait on that behave like the value they wrap |
| **Waiting on several objects** | `select` over queues, mailboxes and stacks of different content types at once, typed and without RTTI |
| **Start-up** | no initialisation call — the kernel brings itself up before `main()`, so a primitive can be declared anywhere |
| **Memory** | a heap with a static/dynamic split, O(1) allocation, an optional garbage collector in two flavours |
| **`mA::` add-on** | smart pointers, containers, streams, channels, a serialiser — opt-in, per header, in a repository of its own: [`microPlasma-add`](https://github.com/timwensky/microPlasma-add) |
| **File system** | microFS: power-fail safe, a checksum on every block, for SD, eMMC, SLC NAND and battery-backed RAM — in a repository of its own under GPL-3.0 or a commercial licence: [`microFS`](https://github.com/timwensky/microFS) |

### No initialisation call

There is no `microPlasma_Init()`. The kernel initialises itself through the
ordinary rules of C++, before `main()` runs, and the order is guaranteed by the
language, not by link order. So an object lives where it belongs — at file
scope, in a module, as a member of another global — and is usable the moment it
is constructed:

```cpp
mP::queue<std::string>  log( 32 );      // file scope, constructed before main()
mP::flags               state;          // ready the moment it is constructed
```

### Waiting on several objects

A task can wait on a queue, a mailbox and a stack at once, each with its own
content type. The first one that is ready hands its item to its own lambda:

```cpp
mP::select( s, &which, mT::timeout::INFINITE,
    mP::on( commands, []( command_t& c ) { handle( c ); } ),
    mP::on( samples,  []( sample_t& v )  { plot( v ); } ) );
```

The content types are resolved at compile time; nothing travels as a blob, and
no RTTI is involved. Switched on with `mP_SUPPORT_SELECT` — see §4.10 of the
manual and `doc/select_examples.cpp`.

### An object holds back only its own interrupts

Locking an object does not shut off everything below the barrier of the kernel.
It masks, in the NVIC, exactly the interrupts registered on that object; every
other interrupt of the application keeps running and waits at most for the
short core lock of the kernel:

```cpp
mP::queue<uint8_t>  rx( 64 );
rx.RegisterIRQn( USART1_IRQn );     // the only interrupt rx ever holds back
```

At 120 MHz such an interrupt waits 53 cycles on average and 298 at most,
against 81 and 407 in a kernel that masks everything below its barrier — see
§3.4 of the manual.

## What it costs

Measured on an STM32L4S5 at 120 MHz, IAR, `-Ohs`, the template configuration.
[`bench/`](bench/README.md) has every number, at 80 MHz as well, and the
programs to measure them yourself.

| | cycles | µs |
|---|---:|---:|
| a semaphore waking a more urgent task | 434 | 3.6 |
| from the interrupt to the task its handler wakes | 522 | 4.4 |
| latency of an interrupt above the barrier of the kernel, at most | 55 | 0.5 |
| latency of an interrupt below the barrier, on average | 53 | 0.4 |
| a tick, however many tasks wait | 43 | 0.4 |

A task switch costs the same however many priorities hold ready tasks, and
the kernel never holds back an interrupt above its barrier, however busy it
is. The smallest program with two tasks is 8 KB of code.

## Supported targets and toolchains

- **Cores:** Cortex-M3, M4, M7 (the FPU is enabled and `s16`–`s31` saved on
  M4/M7). In production on the M4; on M3 and M7 every example has run in the
  C-SPY simulator, not yet on a chip
- **IAR EWARM (ICCARM)** — the primary toolchain, used in production
- **GCC / armclang** — supported through `src/microGCC.S`; the C++ layer is
  toolchain-neutral, with only thirteen `__ICCARM__` sites in the kernel

> `src/microGCC.S` is a faithful translation of the IAR context switch and its
> instruction sequence is identical. It has run on a Cortex-M4 with FPU
> (STM32L4R5): every example and every check, among them one for the floating
> point registers across a task switch. Cortex-M3 and M7 have not been run
> with GCC yet.

## Layout

```
microPlasma.hpp        the master header - include this
microPlasma.cpp        the kernel body
inc/                   the kernel, layered by number (00_lock ... 08_select)
cfg/                   the configuration template - copy it into your project
src/                   microIAR.s / microGCC.S    the context switch (required)
                       syslockIAR.cpp / syslockGCC.cpp   heap and guard locks (optional)
doc/                   the user manual (PDF) and select_examples.cpp
examples/              29 examples, one topic each, and sim/ to run them in the simulator
bench/                 measurements on an STM32L4S5: what the kernel costs
```

The `mA::` add-on library is not part of this repository. It lives in its own,
[`microPlasma-add`](https://github.com/timwensky/microPlasma-add), and is opt-in per header.

## Getting started

**1. Copy the configuration into your project.** `cfg/microPlasma_cfg.hpp` is a
template. Each project keeps its own copy and edits that one — several switches
change the layout of control blocks, so the kernel, your application and every
library built against it must see the *same* configuration.

**2. Add the include paths** for `microPlasma.hpp`, `inc/` and your copy of
`cfg/` — and, if you want the add-on library, for [`microPlasma-add`](https://github.com/timwensky/microPlasma-add).

**3. Add the context switch** for your toolchain: `src/microIAR.s` on IAR,
`src/microGCC.S` on GCC or armclang. This is not optional — it contains
`PendSV_Handler` and `SVC_Handler`.

> **Point the assembler's include path at the same `microPlasma_cfg.hpp` the
> compiler sees.** The context switch evaluates `mP_CORTEX_Mx` itself. If the
> two paths diverge, the FPU can be enabled by one half of the system and never
> saved by the other — it compiles, it never faults, and float results are wrong
> only under load.

> **On GCC, do not build with `-ffreestanding`.** Task entries, timer callbacks
> and the idle hook are `std::function`, and since GCC 12 libstdc++ guards
> `std::function` with `_GLIBCXX_HOSTED`. The flag removes it silently and the
> kernel stops compiling. microPlasma needs a hosted libstdc++ — but it takes
> only six headers from it: `<cstdint>`, `<cstddef>`, `<cstdlib>`, `<cstring>`,
> `<functional>` and `<type_traits>`.

> **microPlasma uses no exceptions and no RTTI.** Its `operator new` returns
> `nullptr` on exhaustion instead of throwing, nothing in the tree catches or
> unwinds, and the production build on IAR runs with both switched off — on
> GCC that is `-fno-exceptions -fno-rtti`. Whether your own project enables
> them is your decision; the kernel does not need them and does not get in
> the way. With GCC, compile with `-fcheck-new` either way: without it the
> compiler takes for granted that `new` never returns `nullptr`, drops your
> check and calls the constructor at address 0.

**4. Set `mP_CORTEX_Mx` and the three NVIC priorities first.** Everything else
in the configuration can be tuned later; those follow your hardware and your
interrupt map, and getting them wrong is not always loud.

Then:

```cpp
#include <string>
#include "microPlasma.hpp"

mP::queue<std::string> q( 4 );              // file scope: the kernel is already up

mP::task producer( []( mP::task *, void * )
{
    for( uint32_t i = 0; ; ++i )
    {
        q.Send( "tick " + std::to_string( i ) );
        mP::task::Delay( mP_MS2TICKS( 500 ) );
    }
} );

mP::task consumer( []( mP::task *, void * )
{
    for( std::string s; q.Receive( s ) == mT::result::OK; )
    {
        // s is a real std::string, moved out of the queue
    }
} );

int main()
{
    mP::kernel::Run();                      // starts scheduling
}
```

`kernel::Run()` never returns. Nothing may suspend before it — there is no
scheduler yet to switch to.

## Documentation

[**doc/microPlasma_UserManual.pdf**](doc/microPlasma_UserManual.pdf) — seven parts,
concept-led rather than exhaustive:

- **I–II** why the kernel exists and the three principles it follows
- **III** the rules you must know: the lock model, the invariant everything
  rests on, the `FromISR` rule, targeted interrupt masking, handles, scheduling
- **IV** the API
- **V** every configuration switch, what it costs and what it breaks
- **VI** the `mA::` add-on library
- **VII** what it costs, measured, and a comparison with FreeRTOS: every
  measurement of [`bench/`](bench/README.md), and what each kernel gives for
  the cycles it spends

Part III is the one to read before writing code. The headers themselves carry
the per-function detail. [`doc/select_examples.cpp`](doc/select_examples.cpp)
holds the complete, compiled examples §4.10 refers to by number.

[**examples/**](examples/README.md) — 29 complete programs, one topic each, from
the first two tasks to interrupts, priority inheritance and tickless mode, the
last one the frame of a whole application. Most keep their tasks at file
scope; ten show tasks as members of classes, made in the constructor of a
global object before `main()` or set up in an `Initialize()`. Each checks what
it shows and ends with `END ok`; all of them run in the C-SPY simulator of IAR
Embedded Workbench, no board needed.

## Status

Published as-is, from a codebase in production use. There is no roadmap and no
free support commitment. Issues are welcome but may go unanswered. Pull
requests are read as proposals: a change that is taken comes with the next
release.

**Commercial support and integration** are available from WyEASE, Tim Wensky —
[wy@microplasma.io](mailto:wy@microplasma.io).

## Licence

MIT — see [LICENSE](LICENSE). Copyright (c) 2026 Tim Wensky.
