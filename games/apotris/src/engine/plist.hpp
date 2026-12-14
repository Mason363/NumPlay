// A std::list of at most N items kept inside the object: what Apotris's engine needs of std::list, without the heap.
// Items keep their address until erased, as in a std::list. A push past N items is dropped.
#pragma once
#include <new>
#include <stdint.h>
#include <string.h>

template <class T, int N> class PList {
    struct Node {
        int16_t prev, next;
    };
    // slot N is the sentinel: its next is the first item, its prev the last
    Node nodes[N + 1];
    alignas(T) unsigned char store[N * sizeof(T)];
    int16_t freeHead;
    int16_t count;

    T* at(int i) { return reinterpret_cast<T*>(store + i * sizeof(T)); }
    const T* at(int i) const { return reinterpret_cast<const T*>(store + i * sizeof(T)); }

    int take() {
        if (freeHead < 0)
            return -1;
        int i = freeHead;
        freeHead = nodes[i].next;
        return i;
    }
    void link(int i, int before) {
        int p = nodes[before].prev;
        nodes[i].prev = (int16_t)p;
        nodes[i].next = (int16_t)before;
        nodes[p].next = (int16_t)i;
        nodes[before].prev = (int16_t)i;
        count++;
    }
    void unlink(int i) {
        nodes[nodes[i].prev].next = nodes[i].next;
        nodes[nodes[i].next].prev = nodes[i].prev;
        nodes[i].next = freeHead;
        freeHead = (int16_t)i;
        count--;
    }

  public:
    template <class L, class V> class It {
        friend class PList;
        L* l;
        int i;

      public:
        It() : l(nullptr), i(N) {}
        It(L* l_, int i_) : l(l_), i(i_) {}
        V& operator*() const { return *l->at(i); }
        V* operator->() const { return l->at(i); }
        It& operator++() {
            i = l->nodes[i].next;
            return *this;
        }
        It operator++(int) {
            It o = *this;
            i = l->nodes[i].next;
            return o;
        }
        It& operator--() {
            i = l->nodes[i].prev;
            return *this;
        }
        It operator--(int) {
            It o = *this;
            i = l->nodes[i].prev;
            return o;
        }
        bool operator==(const It& o) const { return i == o.i; }
        bool operator!=(const It& o) const { return i != o.i; }
    };
    template <class L, class V> class RIt {
        L* l;
        int i;

      public:
        RIt(L* l_, int i_) : l(l_), i(i_) {}
        V& operator*() const { return *l->at(i); }
        RIt& operator++() {
            i = l->nodes[i].prev;
            return *this;
        }
        RIt operator++(int) {
            RIt o = *this;
            i = l->nodes[i].prev;
            return o;
        }
        bool operator==(const RIt& o) const { return i == o.i; }
        bool operator!=(const RIt& o) const { return i != o.i; }
    };
    typedef It<PList, T> iterator;
    typedef It<const PList, const T> const_iterator;
    typedef RIt<PList, T> reverse_iterator;

    PList() { clear(); }

    void clear() {
        nodes[N].prev = nodes[N].next = N;
        for (int i = 0; i < N; i++)
            nodes[i].next = (int16_t)(i + 1 < N ? i + 1 : -1);
        freeHead = N > 0 ? 0 : -1;
        count = 0;
    }

    int size() const { return count; }
    bool empty() const { return count == 0; }

    iterator begin() { return iterator(this, nodes[N].next); }
    iterator end() { return iterator(this, N); }
    const_iterator begin() const { return const_iterator(this, nodes[N].next); }
    const_iterator end() const { return const_iterator(this, N); }
    reverse_iterator rbegin() { return reverse_iterator(this, nodes[N].prev); }
    reverse_iterator rend() { return reverse_iterator(this, N); }

    T& front() { return *at(nodes[N].next); }
    T& back() { return *at(nodes[N].prev); }
    const T& front() const { return *at(nodes[N].next); }
    const T& back() const { return *at(nodes[N].prev); }

    void push_back(const T& v) {
        int i = take();
        if (i < 0)
            return;
        new (at(i)) T(v);
        link(i, N);
    }
    void push_front(const T& v) {
        int i = take();
        if (i < 0)
            return;
        new (at(i)) T(v);
        link(i, nodes[N].next);
    }
    template <class... A> void emplace_back(A... a) {
        int i = take();
        if (i < 0)
            return;
        new (at(i)) T(a...);
        link(i, N);
    }
    void pop_back() {
        if (count)
            unlink(nodes[N].prev);
    }
    void pop_front() {
        if (count)
            unlink(nodes[N].next);
    }
    iterator erase(iterator it) {
        int next = nodes[it.i].next;
        if (it.i != N)
            unlink(it.i);
        return iterator(this, next);
    }
    // keep the items in order, the first placed where `before` is (for the bot's sorted move list)
    void insert(iterator before, const T& v) {
        int i = take();
        if (i < 0)
            return;
        new (at(i)) T(v);
        link(i, before.i);
    }
};
