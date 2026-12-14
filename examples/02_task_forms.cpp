/*******************************************************************************
 * Copyright (c) 2026 Tim Wensky
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 ******************************************************************************/

/*******************
 * EXAMPLE 02: the ways to make a task, and to wait for its end
 *******************************************************************************
 *
 * what it shows:
 *   - a worker gets an argument through arg_p
 *   - mT::create::TASK_SUSPENDED: the task waits for Resume()
 *   - mT::create::TASK_LAUNCH: the task runs each time Launch() is called
 *   - mP::task::Run() makes a task on the heap, mP::task::Delete() takes it
 *     away again
 *   - a lambda that captures, in a task made inside another task; Wait()
 *     joins it: it returns once the worker has ended
 *   - mP::task::Completed(): a task that has always ended, for a task
 *     pointer that has nothing to run
 *   - a task as a member of a class, in two forms: made in the constructor -
 *     microPlasma is up before main(), so the constructor of a global object
 *     may create tasks - and made without a worker and set up later, in an
 *     Initialize() that main() calls before mP::kernel::Run()
 *
 * what to watch:
 *   - a lambda that captures by reference must not outlive what it
 *     captures. here the creating task waits for the end with Wait() before
 *     the captured variable goes out of scope
 *   - no task runs before mP::kernel::Run(): a constructor that runs before
 *     main() may create a task whose worker uses members declared after it.
 *     an object created while the system runs - in a task, say - is a
 *     different matter: a more urgent task created in its constructor starts
 *     at once, perhaps before the rest of the object is constructed. declare
 *     the task members last, or set the tasks up in Initialize()
 *
 * config: (none)
 *
 ******************************************************************************/
#include "microPlasma.hpp"
#include "example.hpp"

using namespace microPlasma;

namespace
{

struct job_t
{
    uint32_t input;
    uint32_t output;
};

job_t    job      = { 21, 0 };
bool     woken    = false;
uint32_t launches = 0;

}   // namespace

/*
 * arg_p: the second parameter of the worker is the pointer given here
 */
mP::task doubler( []( mP::task *, void *arg_p )
{
    job_t *job_p = static_cast<job_t *>( arg_p );

    job_p->output = 2 * job_p->input;
}, &job, 10, example::STACK );

/*
 * created suspended: it does not run before somebody calls Resume()
 */
mP::task sleeper( []( mP::task *, void * )
{
    woken = true;
}, 11, example::STACK, mT::create::TASK_SUSPENDED );

/*
 * a launch task: it runs once per Launch(), and can be launched again once
 * its worker has returned
 */
mP::task launcher( []( mP::task *, void * )
{
    ++launches;
}, 12, example::STACK, mT::create::TASK_LAUNCH );

/*
 * a task as a member, made in the constructor
 */
class CCounter
{
    public:
        static constexpr uint32_t PRIORITY = 13;

    public:
        CCounter():
            _task( [this]( mP::task *, void * ) { count(); }, PRIORITY, example::STACK )
        {
        }

        uint32_t Counted() const
        {
            return( _counted );
        }

    private:
        void count()
        {
            for( uint32_t i = 0; i < 3; ++i )
            {
                ++_counted;
                mP::task::Delay( 1 );
            }
        }

    private:
        uint32_t _counted = 0;
        mP::task _task;                 // the task member last
};

/*
 * a task as a member, made without a worker and set up in Initialize()
 */
class CCounterLater
{
    public:
        static constexpr uint32_t PRIORITY = 14;

    public:
        void Initialize()
        {
            _task( [this]( mP::task *, void * ) { count(); }, PRIORITY, example::STACK );
        }

        uint32_t Counted() const
        {
            return( _counted );
        }

    private:
        void count()
        {
            for( uint32_t i = 0; i < 3; ++i )
            {
                ++_counted;
                mP::task::Delay( 1 );
            }
        }

    private:
        uint32_t _counted = 0;
        mP::task _task;                 // no worker yet
};

CCounter      counter;
CCounterLater counterLater;

mP::task checker( []( mP::task *, void * )
{
    expect( job.output == 42, "the worker got its argument through arg_p and doubled it" );

    /*
     * suspended until Resume()
     */
    expect( sleeper.GetState() == mT::state::SUSPENDED, "the task created with TASK_SUSPENDED waits" );
    sleeper.Resume();
    expect( woken, "Resume() started it; being more urgent, it ran at once" );

    /*
     * launched on demand
     */
    expect( launches == 0, "a TASK_LAUNCH task does not start by itself" );
    expect( launcher.Launch(), "Launch() starts it" );
    expect( launches == 1, "its worker ran once" );
    expect( launcher.Launch(), "once its worker has returned it can be launched again" );
    expect( launches == 2, "and it ran a second time" );

    /*
     * a task on the heap
     */
    uint32_t   steps = 0;
    mP::task  *heapTask_p = mP::task::Run( [&steps]( mP::task *, void * )
    {
        steps = 3;
    }, 9, example::STACK );

    expect( heapTask_p->Wait( 10 ) == mT::result::OK, "the task made by Run() has ended: Wait() returns OK" );
    expect( steps == 3,                                "its worker wrote into the captured variable" );
    mP::task::Delete( heapTask_p );

    /*
     * a lambda with captures, joined with Wait()
     */
    uint32_t sum = 0;
    {
        mP::task adder( [&sum]( mP::task *, void * )
        {
            for( uint32_t i = 1; i <= 10; ++i )
            {
                sum += i;
                mP::task::Delay( 1 );
            }
        }, 8, example::STACK );

        expect( adder.Wait( 100 ) == mT::result::OK, "Wait() returned once the worker had ended" );
    }
    expect( sum == 55, "the task added 1 to 10 into the variable it captured" );

    /*
     * nothing to run
     */
    mP::task *none_p = mP::task::Completed();

    expect( none_p->Wait( mT::timeout::NONE ) == mT::result::OK, "Wait() on Completed() returns OK at once" );
    expect( none_p->GetState() == mT::state::DELETED,             "Completed() is a task that has ended" );

    /*
     * the tasks of the two classes
     */
    expect( counter.Counted() == 3,      "the task made in the constructor of a global object ran" );
    expect( counterLater.Counted() == 3, "so did the one set up in Initialize() before Run()" );

    finish();
}, 20, example::STACK );

int main()
{
    counterLater.Initialize();
    mP::kernel::Run();
}
