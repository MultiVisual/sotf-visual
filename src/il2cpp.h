// Thin helpers over the public IL2CPP API exported by GameAssembly.dll.
#pragma once
#include "common.h"
#include <string>
#include <vector>
#include <cstring>

typedef void Class; typedef void Method; typedef void Field; typedef void Obj;
#define API(r, n, ...) typedef r (*n##_t)(__VA_ARGS__); inline n##_t n;
API(void*, il2cpp_domain_get)
API(void**, il2cpp_domain_get_assemblies, void*, size_t*)
API(void*, il2cpp_assembly_get_image, void*)
API(void*, il2cpp_thread_current)
API(Class*, il2cpp_class_from_name, void*, const char*, const char*)
API(Class*, il2cpp_class_get_parent, Class*)
API(void*, il2cpp_class_get_type, Class*)
API(Obj*, il2cpp_type_get_object, void*)
API(void*, il2cpp_class_get_methods, Class*, void**)
API(const char*, il2cpp_method_get_name, Method*)
API(unsigned, il2cpp_method_get_param_count, Method*)
API(void*, il2cpp_method_get_param, Method*, unsigned)
API(char*, il2cpp_type_get_name, void*)
API(void, il2cpp_free, void*)
API(Field*, il2cpp_class_get_field_from_name, Class*, const char*)
API(size_t, il2cpp_field_get_offset, Field*)
API(void, il2cpp_field_static_get_value, Field*, void*)
API(Obj*, il2cpp_runtime_invoke, Method*, void*, void**, Obj**)
API(void, il2cpp_runtime_class_init, Class*)
API(void*, il2cpp_object_unbox, Obj*)
API(void*, il2cpp_resolve_icall, const char*)
API(uintptr_t, il2cpp_gchandle_new, Obj*, bool)
API(uintptr_t, il2cpp_gchandle_new_weakref, Obj*, bool)
API(Obj*, il2cpp_gchandle_get_target, uintptr_t)
API(void, il2cpp_gchandle_free, uintptr_t)
API(Class*, il2cpp_object_get_class, Obj*)
API(bool, il2cpp_class_has_parent, Class*, Class*)
API(Obj*, il2cpp_object_new, Class*)
API(Obj*, il2cpp_string_new, const char*)
API(void, il2cpp_gc_wbarrier_set_field, Obj*, void**, void*)
API(void*, il2cpp_class_get_nested_types, Class*, void**)
API(const char*, il2cpp_class_get_name, Class*)

inline int g_missing;
inline Class* FindClass(const char* ns, const char* name) {
    size_t n = 0;
    void** a = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &n);
    for (size_t i = 0; i < n; i++)
        if (Class* k = il2cpp_class_from_name(il2cpp_assembly_get_image(a[i]), ns, name)) return k;
    Log("missing class %s.%s", ns, name); g_missing++;
    return nullptr;
}
inline Method* FindMethod(Class* k, const char* name, std::vector<const char*> types = {}) {
    if (!k) return nullptr;
    void* it = nullptr;
    while (Method* m = il2cpp_class_get_methods(k, &it)) {
        if (strcmp(il2cpp_method_get_name(m), name) || il2cpp_method_get_param_count(m) != types.size()) continue;
        bool ok = true;
        for (unsigned i = 0; ok && i < types.size(); i++) {
            char* t = il2cpp_type_get_name(il2cpp_method_get_param(m, i));
            ok = !strcmp(t, types[i]);
            il2cpp_free(t);
        }
        if (ok) return m;
    }
    Log("missing method %s", name); g_missing++;
    return nullptr;
}
inline Field* FindField(Class* k, const char* name) {
    Field* f = k ? il2cpp_class_get_field_from_name(k, name) : nullptr;
    if (!f) { Log("missing field %s", name); g_missing++; }
    return f;
}
inline size_t Off(Class* k, const char* name) { Field* f = FindField(k, name); return f ? il2cpp_field_get_offset(f) : 0; }
inline int EnumVal(Class* k, const char* name) {
    int v = -1; if (Field* f = FindField(k, name)) il2cpp_field_static_get_value(f, &v); return v;
}
inline Obj* Invoke(Method* m, void* self = nullptr, void** args = nullptr) {
    if (!m) return nullptr;
    Obj* ex = nullptr;
    Obj* r = il2cpp_runtime_invoke(m, self, args, &ex);
    if (ex) { static int logged; if (logged++ < 20) Log("exception in %s", il2cpp_method_get_name(m)); return nullptr; }
    return r;
}
inline Obj* StaticObj(Field* f) { Obj* o = nullptr; if (f) il2cpp_field_static_get_value(f, &o); return o; }
template <class T> inline T& At(Obj* o, size_t off) { return *(T*)((char*)o + off); }
inline int ArrLen(Obj* a) { return a ? At<int>(a, 0x18) : 0; }
template <class T> inline T& ArrAt(Obj* a, int i) { return ((T*)((char*)a + 0x20))[i]; }

inline Obj* TypeObj(Class* k) {   // System.Type of a class, kept alive for the whole session
    Obj* t = k ? il2cpp_type_get_object(il2cpp_class_get_type(k)) : nullptr;
    if (t) il2cpp_gchandle_new(t, false);
    return t;
}
inline bool Alive(Obj* o) { return o && At<void*>(o, 0x10); }   // UnityEngine.Object.m_CachedPtr is zero once destroyed
inline std::wstring Str(Obj* s) { return s ? std::wstring((wchar_t*)((char*)s + 0x14), At<int>(s, 0x10)) : std::wstring(); }
template <class T> inline T Unbox(Obj* b, T def) { return b ? *(T*)il2cpp_object_unbox(b) : def; }
template <class F> inline F Icall(const char* n) { F f = (F)il2cpp_resolve_icall(n); if (!f) { Log("missing icall %s", n); g_missing++; } return f; }
