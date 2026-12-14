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
 * double linked list
 *
 ******************************************************************************/
#ifndef __DLL_HPP__
#define __DLL_HPP__

/**
 * include files
 *******************************************************************************
 */

/**
 * namespace
 *******************************************************************************
 */
namespace dll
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
    #define DLL_INLINE                  inline __attribute__((always_inline))
#else
    #define DLL_INLINE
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
/*
 * Tag tells apart several places of one class in lists of the same T: a class
 * that has to stand in two lists of T at the same time derives from node<T>
 * and from node<T, Tag>, and each list<T, Tag> links through its own node.
 * the pointers in both lists are T *, so no list needs a pointer adjustment.
 * without a Tag, list<T> links through node<T>
 */
class link;
template<class T, class Tag> class node;

template<class T = link, class Tag = void> class list
{
    public:
        list();
        list( T *head_p );

        /*
         * take the items of other over and link them to this list; other is
         * empty then. the assignment does not keep the items this list held:
         * assign only to an empty list
         */
        list( list& other );
        list& operator = ( list& other );

        DLL_INLINE void  AddHead( T *node_p );
        DLL_INLINE void  AddTail( T *node_p );
        DLL_INLINE void  Remove( T *node_p );
        DLL_INLINE T    *RemoveHead();
        DLL_INLINE T    *RemoveTail();
        DLL_INLINE void  InsertBefore( T *befr_p, T *node_p );
        DLL_INLINE void  InsertAfter( T *aftr_p, T *node_p );
        DLL_INLINE T    *GetHead() const;
        DLL_INLINE T    *GetTail() const;
        DLL_INLINE T    *GetNext( T *node_p ) const;
        DLL_INLINE T    *GetPrev( T *node_p ) const;
        DLL_INLINE T    *GetNext( T *node_p, T *end_p ) const;
        DLL_INLINE T    *GetPrev( T *node_p, T *end_p ) const;
        DLL_INLINE T    *Purge();

        template<bool forward = true>
        DLL_INLINE T    *Rotate();
        
        template<bool forward = true>
        DLL_INLINE T    *RotateNoCheck();

        DLL_INLINE void  SetHead( T *node_p );
        DLL_INLINE bool  IsEmpty() const;

        /*
         * exchanges the items of first and second and links each item to its
         * new list
         */
        friend void swap( list& first, list& second )
        {
            T *swapHead_p  = first. _head_p;
            first. _head_p = second._head_p;
            second._head_p = swapHead_p;

            first. setList();
            second.setList();
        }

    private:
        DLL_INLINE void  setList();

    private:
        T *_head_p;

    friend class node<T, Tag>;
};

template<class T = link, class Tag = void> class node
{
    public:
        node(): _prev_p( nullptr ),
                _next_p( nullptr ),
                _list_p( nullptr )
        {
        }

        DLL_INLINE dll::list<T, Tag> *List() const;
        DLL_INLINE void               Remove();
        DLL_INLINE T                 *Next() const;
        DLL_INLINE T                 *Prev() const;
        DLL_INLINE T                 *NextNoCheck() const;
        DLL_INLINE T                 *PrevNoCheck() const;

    private:
        T            *_prev_p;
        T            *_next_p;
        list<T, Tag> *_list_p;

    friend class list<T, Tag>;
};

/*
 * simple node link without type
 */
class link: public node<link> { };

/**
 * class inline functions
 *******************************************************************************
 */
template<class T, class Tag>
list<T, Tag>::list()
    : _head_p( nullptr )
{
}

template<class T, class Tag>
list<T, Tag>::list( T *head_p )
    : _head_p( nullptr )
{
    AddHead( head_p );
}

template<class T, class Tag>
list<T, Tag>::list( list& other )
{
    _head_p       = other._head_p;
    other._head_p = nullptr;

    setList();
}

template<class T, class Tag>
list<T, Tag>& list<T, Tag>::operator = ( list& other )
{

    if( this != &other )
    {
        _head_p       = other._head_p;
        other._head_p = nullptr;

        setList();
    }

    return( *this );
}

template<class T, class Tag>
void list<T, Tag>::AddHead( T *node_p )
{

    if( _head_p == nullptr )
    {
        node_p->node<T, Tag>::_next_p = node_p;
        node_p->node<T, Tag>::_prev_p = node_p;
    }
    else
    {
        node_p->node<T, Tag>::_next_p                     = _head_p;
        node_p->node<T, Tag>::_prev_p                     = _head_p->node<T, Tag>::_prev_p;
        (node_p->node<T, Tag>::_next_p)->node<T, Tag>::_prev_p = node_p;
        (node_p->node<T, Tag>::_prev_p)->node<T, Tag>::_next_p = node_p;
    }

    node_p->node<T, Tag>::_list_p = this;
    _head_p                  = node_p;
}

template<class T, class Tag>
void list<T, Tag>::AddTail( T *node_p )
{

    if( _head_p == nullptr )
    {
        _head_p                  = node_p;
        node_p->node<T, Tag>::_next_p = node_p;
        node_p->node<T, Tag>::_prev_p = node_p;
    }
    else
    {
        node_p->node<T, Tag>::_next_p                     = _head_p;
        node_p->node<T, Tag>::_prev_p                     = _head_p->node<T, Tag>::_prev_p;
        (node_p->node<T, Tag>::_next_p)->node<T, Tag>::_prev_p = node_p;
        (node_p->node<T, Tag>::_prev_p)->node<T, Tag>::_next_p = node_p;
    }

    node_p->node<T, Tag>::_list_p = this;
}

template<class T, class Tag>
void list<T, Tag>::Remove( T *node_p )
{

    if( node_p == node_p->node<T, Tag>::_next_p )
    {
        _head_p = nullptr;
    }
    else
    {
        (node_p->node<T, Tag>::_prev_p)->node<T, Tag>::_next_p = node_p->node<T, Tag>::_next_p;
        (node_p->node<T, Tag>::_next_p)->node<T, Tag>::_prev_p = node_p->node<T, Tag>::_prev_p;

        if( _head_p == node_p )
        {
            _head_p  = node_p->node<T, Tag>::_next_p;
        }

    }

    node_p->node<T, Tag>::_list_p = nullptr;
}

template<class T, class Tag>
T *list<T, Tag>::RemoveHead()
{
    T *head_p = _head_p;

    if( head_p != nullptr )
    {

        if( head_p == head_p->node<T, Tag>::_next_p )
        {
            _head_p = nullptr;
        }
        else
        {
            (head_p->node<T, Tag>::_prev_p)->node<T, Tag>::_next_p = head_p->node<T, Tag>::_next_p;
            (head_p->node<T, Tag>::_next_p)->node<T, Tag>::_prev_p = head_p->node<T, Tag>::_prev_p;
            _head_p                                      = head_p->node<T, Tag>::_next_p;
        }

        head_p->node<T, Tag>::_list_p = nullptr;
    }

    return( head_p );
}

template<class T, class Tag>
T *list<T, Tag>::RemoveTail()
{
    T *tail_p = _head_p;

    if( tail_p != nullptr )
    {

        if( tail_p == tail_p->node<T, Tag>::_prev_p )
        {
            _head_p = nullptr;
        }
        else
        {
            tail_p                                       = tail_p->node<T, Tag>::_prev_p;
            (tail_p->node<T, Tag>::_prev_p)->node<T, Tag>::_next_p = tail_p->node<T, Tag>::_next_p;
            (tail_p->node<T, Tag>::_next_p)->node<T, Tag>::_prev_p = tail_p->node<T, Tag>::_prev_p;
        }

        tail_p->node<T, Tag>::_list_p = nullptr;
    }

    return( tail_p );
}

template<class T, class Tag>
void list<T, Tag>::InsertBefore( T *befr_p, T *node_p )
{
    node_p->node<T, Tag>::_list_p                     = this;
    node_p->node<T, Tag>::_next_p                     = befr_p;
    node_p->node<T, Tag>::_prev_p                     = befr_p->node<T, Tag>::_prev_p;
    befr_p->node<T, Tag>::_prev_p                     = node_p;
    (node_p->node<T, Tag>::_prev_p)->node<T, Tag>::_next_p = node_p;

    if( _head_p == befr_p )
    {
        _head_p  = node_p;
    }

}

template<class T, class Tag>
void list<T, Tag>::InsertAfter( T *aftr_p, T *node_p )
{
    node_p->node<T, Tag>::_list_p                     = this;
    node_p->node<T, Tag>::_prev_p                     = aftr_p;
    node_p->node<T, Tag>::_next_p                     = aftr_p->node<T, Tag>::_next_p;
    aftr_p->node<T, Tag>::_next_p                     = node_p;
    (node_p->node<T, Tag>::_next_p)->node<T, Tag>::_prev_p = node_p;
}

template<class T, class Tag>
T *list<T, Tag>::GetHead() const
{
    return( _head_p );
}

template<class T, class Tag>
T *list<T, Tag>::GetTail() const
{
    return( ( _head_p != nullptr ) ? _head_p->node<T, Tag>::_prev_p : nullptr );
}

template<class T, class Tag>
T *list<T, Tag>::GetNext( T *node_p ) const
{
    return( ( node_p->node<T, Tag>::_next_p != _head_p ) ? node_p->node<T, Tag>::_next_p : nullptr );
}

template<class T, class Tag>
T *list<T, Tag>::GetPrev( T *node_p ) const
{
    return( ( node_p != _head_p ) ? node_p->node<T, Tag>::_prev_p : nullptr );
}

template<class T, class Tag>
T *list<T, Tag>::GetNext( T *node_p, T *end_p ) const
{
    return( ( node_p->node<T, Tag>::_next_p != end_p ) ? node_p->node<T, Tag>::_next_p : nullptr );
}

template<class T, class Tag>
T *list<T, Tag>::GetPrev( T *node_p, T *end_p ) const
{
    return( ( node_p->node<T, Tag>::_prev_p != end_p ) ? node_p->node<T, Tag>::_prev_p : nullptr );
}

template<class T, class Tag>
T *list<T, Tag>::Purge()
{
    T *head_p = _head_p;
    _head_p   = nullptr;

    return( head_p );
}

template<class T, class Tag>
template<bool forward>
T *list<T, Tag>::Rotate()
{
    
    if( _head_p != nullptr )
    {
        
        if constexpr ( forward )
        {
            _head_p = _head_p->node<T, Tag>::_next_p;
        }
        else
        {
            _head_p = _head_p->node<T, Tag>::_prev_p;
        }
        
    }
    
    return( _head_p );
}

template<class T, class Tag>
template<bool forward>
T *list<T, Tag>::RotateNoCheck()
{
        
    if constexpr ( forward )
    {
        _head_p = _head_p->node<T, Tag>::_next_p;
    }
    else
    {
        _head_p = _head_p->node<T, Tag>::_prev_p;
    }
        
    return( _head_p );
}

template<class T, class Tag>
void list<T, Tag>::SetHead( T *node_p )
{
    _head_p = node_p;
}

template<class T, class Tag>
bool list<T, Tag>::IsEmpty() const
{
    return( _head_p == nullptr );
}

template<class T, class Tag>
void list<T, Tag>::setList()
{

    if( T *node_p = _head_p; node_p != nullptr )
    {

        do
        {
            node_p->node<T, Tag>::_list_p = this;
            node_p = node_p->node<T, Tag>::_next_p;
        }
        while( node_p != _head_p );

    }

}

/*
 * node implementation
 *******************************************************************************
 */
template<class T, class Tag>
dll::list<T, Tag> *node<T, Tag>::List() const
{
    return( _list_p );
}

template<class T, class Tag>
void node<T, Tag>::Remove()
{

    if( _list_p != nullptr )
    {
        _list_p->Remove( (T *) this );
    }

}

template<class T, class Tag>
T *node<T, Tag>::Next() const
{
    return( ( ( _list_p != nullptr ) && ( _next_p != _list_p->_head_p ) ) ? _next_p : nullptr );
}

template<class T, class Tag>
T *node<T, Tag>::Prev() const
{
    return( ( ( _list_p != nullptr ) && ( (T *) this != _list_p->_head_p ) ) ? _prev_p : nullptr );
}

template<class T, class Tag>
T *node<T, Tag>::NextNoCheck() const
{
    return( _next_p );
}

template<class T, class Tag>
T *node<T, Tag>::PrevNoCheck() const
{
    return( _prev_p );
}

/**
 * global macro undefinition
 *******************************************************************************
 */
#undef DLL_INLINE

/**
 * namespace end
 *******************************************************************************
 */
};  // namespace dll

#endif

