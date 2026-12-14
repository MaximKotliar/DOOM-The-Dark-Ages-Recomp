// Two small maths functions the engine's shadow setup (GatherShadowCasters, 0x140c0a260) calls for every object and
// light, written natively (native.txt). The translated versions spend most of their time moving registers in and out
// and saving and restoring xmm6-15 on the guest stack; these do only the arithmetic.
// Results are bit-identical to the translated code, including the volatile registers it leaves behind (the callers
// are built with whole-program optimization and may read them): every multiply and add stays separate and in the
// same order (x86 has no fused multiply-add here), and comparisons are the same ordered "less than".
// RT_NATIVE_OFF=14217fe50,14217eb10 switches back to the translated versions.
#include "cpu.h"

#pragma clang fp contract(off)

static inline v4f ld4(uint64_t a) {
    v4f v;
    memcpy(&v, (void *)(uintptr_t)a, 16);
    return v;
}
static inline void st4(uint64_t a, v4f v) {
    memcpy((void *)(uintptr_t)a, &v, 16);
}
static inline v4f splat(v4f v, int i) {
    return (v4f){ v[i], v[i], v[i], v[i] };
}
static inline XMM xf(v4f v) {
    XMM x;
    x.vf = v;
    return x;
}
static inline XMM xi(v4i v) {
    XMM x;
    x.vi = v;
    return x;
}
static inline v4i lt(v4f a, v4f b) {
    return (v4i)(a < b);
}

// 0x14217fe50: out = a * b for row-major 4x4 float matrices: rcx = a, rdx = b, r8 = out (may alias a or b: every
// input is read first). Each row is ((a.y*b1 + a.x*b0) + a.z*b2) + a.w*b3.
// Leaves rax = r11 = the entry rsp, xmm0 = the last row, xmm1 = b0, xmm2-4 = a1.w*b3, a2.w*b3, a3.w*b3, xmm5 = b2.
void N_mat4_mul(CPU *c) {
    v4f a[4], b[4];
    for (int i = 0; i < 4; i++) a[i] = ld4(c->rcx + 16 * i), b[i] = ld4(c->rdx + 16 * i);
    v4f r[4], w3[4];
    for (int i = 0; i < 4; i++) {
        w3[i] = splat(a[i], 3) * b[3];
        r[i] = ((splat(a[i], 1) * b[1] + splat(a[i], 0) * b[0]) + splat(a[i], 2) * b[2]) + w3[i];
    }
    for (int i = 0; i < 4; i++) st4(c->r8 + 16 * i, r[i]);
    c->rax = c->r11 = c->rsp;
    c->xmm[0] = xf(r[3]);
    c->xmm[1] = xf(b[0]);
    c->xmm[2] = xf(w3[1]);
    c->xmm[3] = xf(w3[2]);
    c->xmm[4] = xf(w3[3]);
    c->xmm[5] = xf(b[2]);
}

// 0x14217eb10: which of 6 planes a box is fully outside of, after the matrix rcx (4 rows) takes it to clip space.
// rdx = the box (min x, y, z, then max x, y, z), r8 = a byte for the result, r9b picks the "w" scale (a nonzero
// r9b: the vector at 0x143986100, else the one at 0x143986130). The 8 corners go as two vectors of 4 (x and y from
// min and max: x0 x1 x0 x1 / y0 y0 y1 y1), one at min z and one at max z.
// Each plane's test ORs the two z-halves' compare masks and ANDs them with that plane's bit mask (0x14aa5c5c0..610);
// a bit set in the OR of all lanes means some corner is inside that plane.
// Writes (bits ^ 0x3f) to [r8] and returns al = (bits != 0x3f), rcx = bits.
void N_box_planes(CPU *c) {
    const uint64_t scale_at = (uint8_t)c->r9 ? 0x143986100ull : 0x143986130ull;
    v4f r0 = ld4(c->rcx), r1 = ld4(c->rcx + 0x10), r2 = ld4(c->rcx + 0x20), r3 = ld4(c->rcx + 0x30);
    float b[6];
    memcpy(b, (void *)(uintptr_t)c->rdx, 24);
    const v4f xs = { b[0], b[3], b[0], b[3] }, ys = { b[1], b[1], b[4], b[4] };
    const v4f z0 = { b[2], b[2], b[2], b[2] }, z1 = { b[5], b[5], b[5], b[5] };

    // each row's x*xs + w + y*ys, then + z*z0 or z*z1 (in this order)
    const v4f px = (splat(r0, 0) * xs + splat(r0, 3)) + splat(r0, 1) * ys;
    const v4f py = (splat(r1, 0) * xs + splat(r1, 3)) + splat(r1, 1) * ys;
    const v4f pz = (splat(r2, 0) * xs + splat(r2, 3)) + splat(r2, 1) * ys;
    const v4f pw = (splat(r3, 0) * xs + splat(r3, 3)) + splat(r3, 1) * ys;
    const v4f x0 = splat(r0, 2) * z0 + px, x1 = splat(r0, 2) * z1 + px;
    const v4f y0 = splat(r1, 2) * z0 + py, y1 = splat(r1, 2) * z1 + py;
    const v4f zz0 = splat(r2, 2) * z0 + pz, zz1 = splat(r2, 2) * z1 + pz;
    const v4f w0 = splat(r3, 2) * z0 + pw, w1 = splat(r3, 2) * z1 + pw;

    const v4f scale = ld4(scale_at), zero_plane = ld4(0x143986100ull);
    const v4f sw0 = w0 * scale, sw1 = w1 * scale;
    const v4i m_c0 = (v4i)ld4(0x14aa5c5c0ull), m_d0 = (v4i)ld4(0x14aa5c5d0ull), m_e0 = (v4i)ld4(0x14aa5c5e0ull);
    const v4i m_f0 = (v4i)ld4(0x14aa5c5f0ull), m_600 = (v4i)ld4(0x14aa5c600ull), m_610 = (v4i)ld4(0x14aa5c610ull);

    const v4i left = (lt(sw1, x1) | lt(sw0, x0)) & m_c0;           // xmm2
    const v4i right = (lt(x1, w1) | lt(x0, w0)) & m_d0;            // xmm15
    const v4i ylo0 = lt(y0, w0);                                   // xmm3
    const v4i bottom = (lt(sw1, y1) | lt(sw0, y0)) & m_e0;         // xmm4
    const v4i top = (lt(y1, w1) | ylo0) & m_f0;                    // xmm5
    const v4i near = (lt(zero_plane, zz1) | lt(zero_plane, zz0)) & m_600;
    const v4i far = (lt(zz1, w1) | lt(zz0, w0)) & m_610;

    const v4i x2 = left | right;
    const v4i all = (bottom | top) | x2 | (near | far);
    const v4i h = __builtin_shufflevector(all, all, 2, 3, 0, 1) | all;
    const v4i q = __builtin_shufflevector(h, h, 1, 0, 1, 0) | h;
    const uint32_t bits = (uint32_t)q[0];

    *(uint8_t *)(uintptr_t)c->r8 = (uint8_t)(bits ^ 0x3f);
    c->rax = bits != 0x3f;
    c->rcx = bits;
    c->r10 = 0x143986100ull;
    c->r11 = c->rsp;
    c->xmm[0] = xi(q);
    c->xmm[1] = xi(h);
    c->xmm[2] = xi(x2);
    c->xmm[3] = xi(ylo0);
    c->xmm[4] = xi(all);
    c->xmm[5] = xi(top);
}
