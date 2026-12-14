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
 * FILE DESCRIPTION
 *******************************************************************************
 *
 * single linked list
 *
 ******************************************************************************/
#ifndef __SLL_HPP__
#define __SLL_HPP__

/**
 * include files
 *******************************************************************************
 */

/**
 * namespace
 *******************************************************************************
 */
namespace sll
{
/**
 * global types
 *******************************************************************************
 */

/**
 * global constants
 *******************************************************************************
 */

/**
 * global macros
 *******************************************************************************
 */
#if defined( __ICCARM__ ) || defined( __CC_ARM ) || defined( __GNUC__ )
    #define SLL_INLINE                  inline __attribute__((always_inline))
#else
    #define SLL_INLINE
#endif

/**
 * global variables
 *******************************************************************************
 */

/**
 * global inline functions
 *******************************************************************************
 */

/**
 * interface & classes
 *******************************************************************************
 */
class link;

template<class T = link> class list
{
    public:
        list();
        list( T *head_p );

        /*
         * take the items of other over and link them to this list; other is
         * empty then. the assignment does not keep the items this list held:
         * assign only to an empty list
         */
        list( list&  other );
        list& operator = ( list& other );

        SLL_INLINE void  AddHead( T *node_p );
        SLL_INLINE void  AddTail( T *node_p );
        SLL_INLINE T    *RemoveHead();
        SLL_INLINE T    *RemoveAfter( T *aftr_p );
        SLL_INLINE void  InsertAfter( T *aftr_p, T *node_p );
        SLL_INLINE T    *GetHead() const;
        SLL_INLINE T    *GetTail() const;
        SLL_INLINE T    *GetNext( T *node_p ) const;
        SLL_INLINE T    *Purge();
        SLL_INLINE bool  IsEmpty() const;

        /*
         * exchanges the items of first and second and links each item to its
         * new list
         */
        friend void swap( list& first, list& second )
        {
            T *swap_p;

            swap_p         = first. _head_p;
            first. _head_p = second._head_p;
            second._head_p = swap_p;

            swap_p         = first. _tail_p;
            first. _tail_p = second._tail_p;
            second._tail_p = swap_p;

            first. setList();
            second.setList();
        }

    private:
        SLL_INLINE void  setList();

     private:
        T *_head_p;
        T *_tail_p;
};

template<class T = link> class node
{
    public:
        node(): _next_p( nullptr ),
                _list_p( nullptr )
        {
        }

        SLL_INLINE list<T> *List() const;
        SLL_INLINE T       *Next() const;
        SLL_INLINE T       *NextNoCheck() const;

    private:
        T       *_next_p;
        list<T> *_list_p;

    friend class list<T>;
};

/*
 * simple link node without type
 */
class link: public node<link> { };

/**
 * class inline functions
 *******************************************************************************
 */
template<class T>
list<T>::list()
    : _head_p( nullptr ),
      _tail_p( nullptr )
{
}

template<class T>
list<T>::list( T *head_p )
    : _head_p( nullptr ),
      _tail_p( nullptr )
{
    AddHead( head_p );
}

template<class T>
list<T>::list( list& other )
{
    _head_p = other._head_p;
    _tail_p = other._tail_p;
    other._head_p = nullptr;
    other._tail_p = nullptr;

    setList();
}

template<class T>
list<T>& list<T>::operator = ( list& other )
{

    if( this != &other )
    {
        _head_p = other._head_p;
        _tail_p = other._tail_p;
        other._head_p = nullptr;
        other._tail_p = nullptr;

        setList();
    }

    return( *this );
}

template<class T>
void list<T>::AddHead( T *node_p )
{

    if( _head_p == nullptr )
    {
        _tail_p                  = node_p;
        node_p->node<T>::_next_p = nullptr;
    }
    else
    {
        node_p->node<T>::_next_p = _head_p;
    }

    node_p->node<T>::_list_p = this;
    _head_p                  = node_p;
}

template<class T>
void list<T>::AddTail( T *node_p )
{

    if( _head_p == nullptr )
    {
        _head_p = node_p;
    }
    else
    {
        _tail_p->node<T>::_next_p = node_p;
    }

    node_p->node<T>::_next_p = nullptr;
    node_p->node<T>::_list_p = this;
    _tail_p                  = node_p;
}

template<class T>
T *list<T>::RemoveHead()
{
    T *head_p = _head_p;

    if( head_p != nullptr )
    {
        head_p->node<T>::_list_p = nullptr;
        _head_p                  = head_p->node<T>::_next_p;

        if( _head_p == nullptr )
        {
            _tail_p =  nullptr;
        }

    }

    return( head_p );
}

template<class T>
T *list<T>::RemoveAfter( T *aftr_p )
{
    T *node_p = aftr_p->node<T>::_next_p;

    if( node_p != nullptr )
    {
        node_p->node<T>::_list_p = nullptr;
        aftr_p->node<T>::_next_p = node_p->node<T>::_next_p;

        if( _tail_p == node_p )
        {
            _tail_p =  aftr_p;
        }

    }

    return( node_p );
}

template<class T>
void list<T>::InsertAfter( T *aftr_p, T *node_p )
{
    node_p->node<T>::_list_p = this;
    node_p->node<T>::_next_p = aftr_p->node<T>::_next_p;
    aftr_p->node<T>::_next_p = node_p;

    if( _tail_p == aftr_p )
    {
        _tail_p =  node_p;
    }

}

template<class T>
T *list<T>::GetHead() const
{
    return( _head_p );
}

template<class T>
T *list<T>::GetTail() const
{
    return( _tail_p );
}

template<class T>
T *list<T>::GetNext( T *node_p ) const
{
    return( node_p->node<T>::_next_p );
}

template<class T>
T *list<T>::Purge()
{
    T *head_p = _head_p;

    _head_p = nullptr;
    _tail_p = nullptr;

    return( head_p );
}

template<class T>
bool list<T>::IsEmpty() const
{
    return( _head_p == nullptr );
}

template<class T>
void list<T>::setList()
{

    for( T *node_p = _head_p; node_p != nullptr; node_p = node_p->node<T>::_next_p )
    {
        node_p->node<T>::_list_p = this;
    }

}

/*
 * node implementation
 *******************************************************************************
 */
template<class T>
list<T> *node<T>::List() const
{
    return( _list_p );
}

template<class T>
T *node<T>::Next() const
{
    return( _next_p );
}

template<class T>
T *node<T>::NextNoCheck() const
{
    return( _next_p );
}

/**
 * global macro undefinition
 *******************************************************************************
 */
#undef SLL_INLINE

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace sll

#endif

