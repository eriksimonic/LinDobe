/* 0296: IDXCoreAdapter QueryState/SetState(AdapterMemoryBudget), on every adapter. Prints FAIL lines and a count.
 * x86_64-w64-mingw32-gcc -O1 -o budget.exe budget.c */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <stdio.h>
DEFINE_GUID(IID_F, 0x78ee5945, 0xc36e, 0x4b13, 0xa6, 0x69, 0x00, 0x5d, 0xd1, 0x1c, 0x0f, 0x06);
DEFINE_GUID(IID_L, 0x526c7776, 0x40e9, 0x459b, 0xb7, 0x11, 0xf3, 0x2a, 0xd7, 0x6d, 0xfc, 0x28);
DEFINE_GUID(IID_A, 0xf0db4c7f, 0xfe5a, 0x42a2, 0xbd, 0x62, 0xf2, 0xa6, 0xcf, 0x6f, 0xc8, 0x3e);
DEFINE_GUID(ATTR, 0x248e2800, 0xa793, 0x4724, 0xab, 0xaa, 0x23, 0xa6, 0xde, 0x1b, 0xe0, 0x90);
typedef void *I;
#define V(o) (*(void ***)(o))
struct group { UINT node, seg; };
struct budget { UINT64 budget, usage, avail, reserved; };
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL " __VA_ARGS__); } } while (0)
int main(void)
{
    HRESULT (WINAPI *create)(REFIID, void **) = (void *)GetProcAddress(LoadLibraryA("dxcore.dll"), "DXCoreCreateAdapterFactory");
    I f, l, a; UINT i, n, s; HRESULT hr; const GUID *at = &ATTR;
    if (create(&IID_F, &f)) return 1;
    hr = ((HRESULT (WINAPI *)(I, UINT, const GUID *, REFIID, void **))V(f)[3])(f, 1, at, &IID_L, &l);
    if (hr) { printf("list %#lx\n", hr); return 1; }
    n = ((UINT (WINAPI *)(I))V(l)[4])(l);
    for (i = 0; i < n; i++)
    {
        char desc[256] = {0}; UINT64 ded = 0, r = 64 << 20;
        ((HRESULT (WINAPI *)(I, UINT, REFIID, void **))V(l)[3])(l, i, &IID_A, &a);
        ((HRESULT (WINAPI *)(I, UINT, size_t, void *))V(a)[6])(a, 2, sizeof(desc), desc);
        ((HRESULT (WINAPI *)(I, UINT, size_t, void *))V(a)[6])(a, 7, sizeof(ded), &ded);
        printf("%s, dedicated %llu MB\n", desc, ded >> 20);
        CHECK(((BOOL (WINAPI *)(I, UINT))V(a)[8])(a, 1), "query not supported\n");
        CHECK(((BOOL (WINAPI *)(I, UINT))V(a)[10])(a, 1), "set not supported\n");
        for (s = 0; s < 2; s++)
        {
            struct group g = {0, s}; struct budget b = {0};
            hr = ((HRESULT (WINAPI *)(I, UINT, size_t, const void *, size_t, void *))V(a)[9])(a, 1, sizeof(g), &g, sizeof(b), &b);
            CHECK(!hr, "query %u %#lx\n", s, hr); printf("  segment %u budget %llu MB reserved %llu\n", s, b.budget >> 20, b.reserved);
            if (!s) CHECK(b.budget == ded, "local budget is not the dedicated memory\n");
            hr = ((HRESULT (WINAPI *)(I, UINT, size_t, const void *, size_t, const void *))V(a)[11])(a, 1, sizeof(g), &g, sizeof(r), &r);
            CHECK(!hr, "set %u %#lx\n", s, hr);
            ((HRESULT (WINAPI *)(I, UINT, size_t, const void *, size_t, void *))V(a)[9])(a, 1, sizeof(g), &g, sizeof(b), &b);
            CHECK(b.reserved == r, "reservation reads back %llu\n", b.reserved);
        }
        hr = ((HRESULT (WINAPI *)(I, UINT, size_t, const void *, size_t, void *))V(a)[9])(a, 1, 0, NULL, 0, NULL);
        CHECK(hr == E_INVALIDARG, "bad arguments give %#lx\n", hr);
    }
    printf("%u adapters, %d failures\n", n, fails); return !!fails;
}
