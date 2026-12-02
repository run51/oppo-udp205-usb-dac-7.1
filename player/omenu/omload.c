// OPPO Music menu (player patch): loader stub, 0x1b0ec00. Derived from oppo-dv-mkv's xtload.c (MIT, see
// LICENSE-oppo-dv-mkv); the place and the import differ, so the two never share anything:
// - place: the unused end of the player program's .bss page. .bss ends at 0x1b0ebd0 (section 0x127e558 + 0x890678),
//   nothing in the program points past it, and the page is mapped RWX (oppo-dv-mkv's stubs live in .text1);
// - import: nanosleep (GOT 0x11d8b44). Only x_thread_delay (0x77f2a8) calls it, from ~1100 call sites that poll in
//   many threads (oppo-dv-mkv uses usleep, GOT 0x11d9224, and refuses to run while that slot is not libc's).
// While omenu.sh has a request pending, the GOT slot points at ol_nanosleep: the first thread that comes through
// claims the request (ldrex/strex), runs it once, stores its result, then goes on into the real nanosleep.
typedef unsigned u32;
struct hdr {
    u32 magic;                              // +0  "OMLD"
    volatile u32 state;                     // +4  0 idle; 1 call requested -> 2 running -> 3 done
    int (*orig)(const void *, void *);      // +8  the real nanosleep
    u32 fn, a0, a1, a2, a3;                 // +12 the call
    volatile int ret;                       // +32
    volatile u32 calls;                     // +36
    int (*hook)(const void *, void *);      // +40 ol_nanosleep (for the script)
    u32 (*mmap)(u32, u32, u32, u32);        // +44 ol_mmap (for the script)
    int (*munmap)(u32, u32);                // +48 ol_munmap (for the script)
};
int ol_nanosleep(const void *req, void *rem);
u32 ol_mmap(u32 addr, u32 len, u32 prot, u32 flags);
int ol_munmap(u32 addr, u32 len);
__attribute__((section(".hdr"), used)) struct hdr ol = {
    0x444c4d4f, 0, 0, 0, 0, 0, 0, 0, 0, 0, ol_nanosleep, ol_mmap, ol_munmap };

u32 ol_mmap(u32 addr, u32 len, u32 prot, u32 flags)   // mmap2(addr, len, prot, flags, -1, 0)
{
    register u32 r0 __asm__("r0") = addr;
    register u32 r1 __asm__("r1") = len;
    register u32 r2 __asm__("r2") = prot;
    register u32 r3 __asm__("r3") = flags;
    register int r4 __asm__("r4") = -1;
    register u32 r5 __asm__("r5") = 0;
    register u32 r7 __asm__("r7") = 192;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7) : "memory");
    return r0;
}

int ol_munmap(u32 addr, u32 len)
{
    register u32 r0 __asm__("r0") = addr;
    register u32 r1 __asm__("r1") = len;
    register u32 r7 __asm__("r7") = 91;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r7) : "memory");
    return (int)r0;
}

int ol_nanosleep(const void *req, void *rem)
{
    u32 s = 1;
    if (ol.state == 1 && __atomic_compare_exchange_n(&ol.state, &s, 2, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
        ol.ret = ((int (*)(u32, u32, u32, u32))ol.fn)(ol.a0, ol.a1, ol.a2, ol.a3);
        ol.calls++;
        __atomic_store_n(&ol.state, 3, __ATOMIC_RELEASE);
    }
    return ol.orig(req, rem);
}
