// GLSL AS C++ (MATERIAL-ENERGY-1 stage 1; shared with REFLECT-ESTIMATOR-1): the types and built-ins a SHIPPED piece of
// plain GLSL needs to compile as C++, so a CPU row evaluates the shipped text itself and never a copy of its formula.
//
// THE CHAIN, one text from the fork to the row (tests/support/glsl_as_cpp.cmake, jah_glsl_as_cpp()):
//   1. the ENGINE's own unwrap step (irisgl/cmake/WrapHlmsPiece.cmake -DUNWRAP=1, the one engine/CMakeLists.txt runs for
//      the ray jobs' glslang): the piece header and end dropped, any other directive mark refused;
//   2. COUNTED REWRITES, each failing the build on a miscount (the only GLSL that is not C++ in the text):
//        `out float `   ->  `float & `          (a GLSL out parameter is a C++ reference)
//        `out vec3 `    ->  `vec3 & `           (REFLECT-ESTIMATOR-1 0-shim: jah_reflect_draw.glsl's frame)
//        `out bool `    ->  `bool & `           (... and its draw's two flags)
//        `float[N](`    ->  `JAH_GLSL_ARRAY(`   (a GLSL array constructor; the macro below makes it a brace list)
//      and any other `out` / `inout` parameter refused;
//   3. the result #included INSIDE namespace jahglsl, after this header, so every call the text makes resolves to the
//      float built-ins below (unqualified lookup stops in the namespace: never the double overloads of <cmath>).
//
// WHAT IT IS NOT: a GPU. Float literals are double in C++ (float in GLSL), so a mixed expression evaluates in double and
// is rounded to float at the next float variable or call - at least as precise as the shader's fp32, never bit-equal to
// it. A row on this shim states laws at the 1e-4 scale or coarser; GPU-equals-text is a GPU fixture's (gi.lobe_parity).
//
// THE INCLUDER defines whatever the text's own includer would (e.g. JAH_SPEC_ALBEDO( k ), the table read) before the
// generated header. Header-only; one translation unit per program (the text's functions are not inline).
#pragma once

#include <cmath>
#include <cstring>

#define JAH_GLSL_ARRAY(...) { __VA_ARGS__ }

namespace jahglsl {

struct vec3 {
    float x, y, z;
    vec3() : x(0.0f), y(0.0f), z(0.0f) {}
    explicit vec3(float s) : x(s), y(s), z(s) {}
    vec3(float a, float b, float c) : x(a), y(b), z(c) {}
};
struct vec4 {
    // (the swizzle .xyz the texts read - jah_hit_bounce.glsl's metal.xyz - as the union's other view of the first three
    // floats: vec3 is three floats, standard layout; GCC and Clang define the read of the other member)
    union {
        struct { float x, y, z, w; };
        vec3 xyz;
    };
    vec4() : x(0.0f), y(0.0f), z(0.0f), w(0.0f) {}
    explicit vec4(float s) : x(s), y(s), z(s), w(s) {}
    vec4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {}
};
struct bvec3 {
    bool x, y, z;
};
struct mat3 {
    // (jah_ray_set.glsl's frame: three columns, read by index; no product - a row that needs one rotates by hand)
    vec3 c[3];
    mat3(vec3 a, vec3 b, vec3 d) : c{ a, b, d } {}
    vec3 operator[](int i) const { return c[i]; }
};
// (REFLECT-ESTIMATOR-1 0-shim: the reflection's draw and the emitter table's pick - jah_reflect_draw.glsl,
// jah_rq_emitters.glsl - read a pixel, a hash and the table's words)
using uint = unsigned int;
struct vec2 {
    float x, y;
    vec2() : x(0.0f), y(0.0f) {}
    explicit vec2(float s) : x(s), y(s) {}
    vec2(float a, float b) : x(a), y(b) {}
};
struct ivec2 {
    int x, y;
    ivec2() : x(0), y(0) {}
    ivec2(int a, int b) : x(a), y(b) {}
};
struct uvec2 {
    uint x, y;
    uvec2() : x(0u), y(0u) {}
    uvec2(uint a, uint b) : x(a), y(b) {}
};
struct uvec3 {
    uint x, y, z;
    uvec3() : x(0u), y(0u), z(0u) {}
    uvec3(uint a, uint b, uint c) : x(a), y(b), z(c) {}
};

inline vec3 operator+(vec3 a, vec3 b) { return vec3(a.x + b.x, a.y + b.y, a.z + b.z); }
inline vec3 operator+(vec3 a, float s) { return vec3(a.x + s, a.y + s, a.z + s); }   // (GLSL: the scalar to every component)
inline vec3 operator+(float s, vec3 a) { return a + s; }
inline vec3 operator-(vec3 a, vec3 b) { return vec3(a.x - b.x, a.y - b.y, a.z - b.z); }
inline vec3 operator-(vec3 a) { return vec3(-a.x, -a.y, -a.z); }
inline vec3 operator*(vec3 a, vec3 b) { return vec3(a.x * b.x, a.y * b.y, a.z * b.z); }
inline vec3 operator*(vec3 a, float s) { return vec3(a.x * s, a.y * s, a.z * s); }
inline vec3 operator*(float s, vec3 a) { return a * s; }
inline vec3 operator/(vec3 a, float s) { return vec3(a.x / s, a.y / s, a.z / s); }
inline vec3 operator/(vec3 a, vec3 b) { return vec3(a.x / b.x, a.y / b.y, a.z / b.z); }

inline float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline vec3 cross(vec3 a, vec3 b) { return vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
inline vec3 normalize(vec3 a) { return a * (1.0f / std::sqrt(dot(a, a))); }

inline float sqrt(float x) { return std::sqrt(x); }
inline float cos(float x) { return std::cos(x); }
inline float sin(float x) { return std::sin(x); }
inline float fract(float x) { return x - std::floor(x); }
inline float min(float a, float b);
inline float max(float a, float b);
// (a float against a literal - a double in C++ - takes the float form, as GLSL's float literal would; two doubles - a
// mixed expression against a literal - compare in double: at least as precise)
inline float max(float a, double b) { return max(a, float(b)); }
inline float max(double a, float b) { return max(float(a), b); }
inline double max(double a, double b) { return a < b ? b : a; }
inline float pow(float x, float y) { return std::pow(x, y); }
inline float log2(float x) { return std::log2(x); }
inline float asin(float x) { return std::asin(x); }
inline float min(float a, float b) { return b < a ? b : a; }
inline float max(float a, float b) { return a < b ? b : a; }
inline int min(int a, int b) { return b < a ? b : a; }
inline int max(int a, int b) { return a < b ? b : a; }
inline vec3 max(vec3 a, vec3 b) { return vec3(max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)); }
inline float clamp(float x, float lo, float hi) { return min(max(x, lo), hi); }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline vec3 mix(vec3 a, vec3 b, float t) { return a + (b - a) * t; }
inline bvec3 greaterThan(vec3 a, vec3 b) { return { a.x > b.x, a.y > b.y, a.z > b.z }; }
inline vec3 mix(vec3 a, vec3 b, bvec3 t) { return vec3(t.x ? b.x : a.x, t.y ? b.y : a.y, t.z ? b.z : a.z); }   // (GLSL: a selection)

// (REFLECT-ESTIMATOR-1 0-shim: what jah_reflect_draw.glsl and jah_rq_emitters.glsl call)
inline vec2 operator+(vec2 a, vec2 b) { return vec2(a.x + b.x, a.y + b.y); }
inline vec2 operator-(vec2 a, vec2 b) { return vec2(a.x - b.x, a.y - b.y); }
inline vec2 operator-(vec2 a, float s) { return vec2(a.x - s, a.y - s); }
inline vec2 operator*(vec2 a, float s) { return vec2(a.x * s, a.y * s); }
inline vec2 operator*(float s, vec2 a) { return a * s; }
inline float abs(float x) { return std::fabs(x); }
inline float inversesqrt(float x) { return 1.0f / std::sqrt(x); }
inline float smoothstep(float e0, float e1, float x)
{
    const float t = clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline vec3 reflect(vec3 i, vec3 n) { return i - n * (2.0f * dot(n, i)); }
inline uint min(uint a, uint b) { return b < a ? b : a; }
inline uint floatBitsToUint(float f)
{
    uint u;
    static_assert(sizeof(u) == sizeof(f), "a GLSL uint is 32 bits");
    std::memcpy(&u, &f, sizeof(u));
    return u;
}
inline float uintBitsToFloat(uint u)
{
    float f;
    std::memcpy(&f, &u, sizeof(f));
    return f;
}
inline vec3 uintBitsToFloat(uvec3 u) { return vec3(uintBitsToFloat(u.x), uintBitsToFloat(u.y), uintBitsToFloat(u.z)); }

}   // namespace jahglsl
