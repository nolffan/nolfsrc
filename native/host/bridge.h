// bridge.h -- calls between the game's code, with 32-bit pointers, and this
// side's, with 64-bit ones (tools/ir32.py has the game's half of the rules).
//
// Thunk<&function>::Call takes what the game passes and calls the function:
// integers and pointers come in 32 bits, floats and doubles as integers of
// their size, and `long` is 32 bits over there. Pointers and handles that
// go back are made to fit (low.h).
#ifndef NOLF_BRIDGE_H
#define NOLF_BRIDGE_H

#include "image.h"
#include "low.h"

#include <string.h>
#include <tuple>
#include <type_traits>

// A pointer for the game: text is text, the rest an address or a token.
// (Interfaces it calls methods of: bridge_plat.cpp.)
template<class T, class = void> struct Pointer {
    static uint32_t To(T* p) { return low_To((const void*)p); }
    static T* From(uint32_t n) { return (T*)low_From(n); }
};
template<class C> struct PointerText {
    static uint32_t To(C* p) { return (uintptr_t)p <= 0xffffffffu ? (uint32_t)(uintptr_t)p : low_String(p); }
    static C* From(uint32_t n) { return (C*)(uintptr_t)n; }
};
template<> struct Pointer<char, void> : PointerText<char> {};
template<> struct Pointer<const char, void> : PointerText<const char> {};

template<class T, class = void> struct Arg;
template<> struct Arg<float> {
    typedef uint32_t In;
    float v;
    explicit Arg(In n) { memcpy(&v, &n, 4); }
    float Get() { return v; }
};
template<> struct Arg<double> {
    typedef uint64_t In;
    double v;
    explicit Arg(In n) { memcpy(&v, &n, 8); }
    double Get() { return v; }
};
template<> struct Arg<bool> {
    typedef uint32_t In;
    bool v;
    explicit Arg(In n) : v((n & 0xff) != 0) {}
    bool Get() { return v; }
};
// `long` and what is defined with it come in 32 bits, with their sign
template<class T> struct Arg<T, std::enable_if_t<(std::is_integral_v<T> || std::is_enum_v<T>)>> {
    typedef uint32_t In;
    T v;
    explicit Arg(In n)
    {
        if constexpr (std::is_signed_v<T>)
            v = (T)(int32_t)n;
        else
            v = (T)n;
    }
    T Get() { return v; }
};
template<class T> struct Arg<T*> {
    typedef uint32_t In;
    T* v;
    explicit Arg(In n) : v(Pointer<T>::From(n)) {}
    T* Get() { return v; }
};
// Where a pointer is to be stored: 32 bits there, 64 here
template<class T> struct Arg<T**> {
    typedef uint32_t In;
    uint32_t* p;
    T* v;
    explicit Arg(In n) : p((uint32_t*)(uintptr_t)n), v(n ? Pointer<T>::From(*p) : NULL) {}
    ~Arg()
    {
        if (p)
            *p = Pointer<T>::To(v);
    }
    T** Get() { return p ? &v : NULL; }
};
template<class T> struct Arg<T&> {
    typedef uint32_t In;
    T* v;
    explicit Arg(In n) : v((T*)(uintptr_t)n) {}
    T& Get() { return *v; }
};

template<class R, class F> inline auto Return(F fn)
{
    if constexpr (std::is_void_v<R>)
        fn();
    else if constexpr (std::is_floating_point_v<R>)
        return fn();
    else if constexpr (std::is_pointer_v<R>)
        return (uint64_t)Pointer<std::remove_pointer_t<R>>::To(fn());
    else if constexpr (std::is_signed_v<R>)
        return (uint64_t)(uint32_t)(int32_t)fn();
    else
        return (uint64_t)(uint32_t)fn();
}

template<auto F, class T = decltype(F)> struct Thunk;
template<auto F, class R, class... A> struct Thunk<F, R (*)(A...)> {
    static auto Call(typename Arg<A>::In... in)
    {
        return Return<R>([&]() -> R { return F(Arg<A>(in).Get()...); });
    }
};
template<auto F, class R, class... A> struct Thunk<F, R (*)(A...) noexcept> {
    static auto Call(typename Arg<A>::In... in)
    {
        return Return<R>([&]() -> R { return F(Arg<A>(in).Get()...); });
    }
};

#define IMPORT(name)        { #name, (void*)Thunk<&name>::Call }
#define IMPORT_AS(name, fn) { #name, (void*)Thunk<&fn>::Call }
#define IMPORT_RAW(name, fn) { #name, (void*)(fn) }

// printf's and scanf's arguments as the game has them: 32-bit slots.
int low_Format(char* pOut, size_t nOut, const char* pFormat, const uint32_t* pArgs);

#endif
