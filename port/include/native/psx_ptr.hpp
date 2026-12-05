/* psx_ptr.hpp: PsxPtr<T> — a 4-byte arena pointer for the native build (ADR-001 variant b).
 *
 * Game struct fields declared PSXPTR(T) expand to PsxPtr<T> natively (and to T* on PS1).
 * The template carries the target type, enforces size (4 bytes like a PS1 pointer), and
 * converts through psx_to_host / psx_from_host at the dereference boundary.
 */
#ifndef PSX_PTR_HPP
#define PSX_PTR_HPP

#include "psx_mem.h"
#include <stddef.h>

extern "C++" {

template<typename T>
class PsxPtr {
    psx_addr_t addr_;
public:
    PsxPtr() : addr_(0) {}
    PsxPtr(decltype(nullptr)) : addr_(0) {}
    PsxPtr(psx_addr_t a) : addr_(a) {}

    template<typename U>
    PsxPtr(PsxPtr<U> o) : addr_(o.raw()) {}

    T* host() const { return static_cast<T*>(psx_to_host(addr_)); }

    T& operator*()  const { return *host(); }
    T* operator->() const { return host(); }
    T& operator[](ptrdiff_t i) const { return host()[i]; }

    PsxPtr operator+(ptrdiff_t n) const { return PsxPtr(addr_ + (psx_addr_t)(n * sizeof(T))); }
    PsxPtr operator-(ptrdiff_t n) const { return PsxPtr(addr_ - (psx_addr_t)(n * sizeof(T))); }
    ptrdiff_t operator-(PsxPtr o) const { return (ptrdiff_t)(addr_ - o.addr_) / (ptrdiff_t)sizeof(T); }
    PsxPtr& operator++()    { addr_ += sizeof(T); return *this; }
    PsxPtr  operator++(int) { PsxPtr t = *this; ++*this; return t; }
    PsxPtr& operator--()    { addr_ -= sizeof(T); return *this; }
    PsxPtr& operator+=(ptrdiff_t n) { addr_ += (psx_addr_t)(n * sizeof(T)); return *this; }
    PsxPtr& operator-=(ptrdiff_t n) { addr_ -= (psx_addr_t)(n * sizeof(T)); return *this; }

    bool operator==(PsxPtr o) const { return addr_ == o.addr_; }
    bool operator!=(PsxPtr o) const { return addr_ != o.addr_; }
    bool operator< (PsxPtr o) const { return addr_ <  o.addr_; }
    bool operator> (PsxPtr o) const { return addr_ >  o.addr_; }
    bool operator<=(PsxPtr o) const { return addr_ <= o.addr_; }
    bool operator>=(PsxPtr o) const { return addr_ >= o.addr_; }

    explicit operator bool()         const { return addr_ != 0; }
    bool operator!()                 const { return addr_ == 0; }
    explicit operator psx_addr_t()   const { return addr_; }
    explicit operator int()          const { return (int)addr_; }

    psx_addr_t raw() const { return addr_; }
};

/* PsxPtr<void>: cannot dereference or do arithmetic, but can hold/compare/convert. */
template<>
class PsxPtr<void> {
    psx_addr_t addr_;
public:
    PsxPtr() : addr_(0) {}
    PsxPtr(decltype(nullptr)) : addr_(0) {}
    PsxPtr(psx_addr_t a) : addr_(a) {}
    template<typename U> PsxPtr(PsxPtr<U> o) : addr_(o.raw()) {}

    void* host() const { return psx_to_host(addr_); }

    bool operator==(PsxPtr o) const { return addr_ == o.addr_; }
    bool operator!=(PsxPtr o) const { return addr_ != o.addr_; }
    explicit operator bool()       const { return addr_ != 0; }
    bool operator!()               const { return addr_ == 0; }
    explicit operator psx_addr_t() const { return addr_; }
    explicit operator int()        const { return (int)addr_; }

    psx_addr_t raw() const { return addr_; }
};

static_assert(sizeof(PsxPtr<void>) == 4, "PsxPtr<void> must be 4 bytes");
static_assert(sizeof(PsxPtr<int>)  == 4, "PsxPtr<T> must be 4 bytes");

template<typename T> bool operator==(PsxPtr<T> p, decltype(nullptr)) { return !p; }
template<typename T> bool operator==(decltype(nullptr), PsxPtr<T> p) { return !p; }
template<typename T> bool operator!=(PsxPtr<T> p, decltype(nullptr)) { return (bool)p; }
template<typename T> bool operator!=(decltype(nullptr), PsxPtr<T> p) { return (bool)p; }

} /* extern "C++" */

#endif /* PSX_PTR_HPP */
