/* Forced include (-include compat.h) for building the armcc 5 sources with arm-none-eabi-gcc.
 * Only maps armcc keywords / intrinsics; src\ stays byte-exact for armcc. */
#ifndef ME3K_GCC_COMPAT_H
#define ME3K_GCC_COMPAT_H
#ifndef __CC_ARM
/* void __svc(0) OS_Svc(int op);  ->  plain prototype; OS_Svc is defined in gcc\port\os_svc.S */
#define __svc(n)
#define __inline inline
#define __forceinline inline __attribute__((always_inline))
#define __declspec(x) __me3k_declspec_##x
#define __me3k_declspec_noreturn __attribute__((noreturn))
#define __nop() __asm__ volatile ("nop")
#define __schedule_barrier() __asm__ volatile ("" ::: "memory")
#define __memory_changed() __asm__ volatile ("" ::: "memory")
#define __force_stores() __asm__ volatile ("" ::: "memory")
#define ME3K_SPIN() __asm__ volatile ("")   /* keeps empty delay loops (armcc -O0 timing) */
#define ME3K_COPY_LIT(d, s) __builtin_strncpy((char *)(d), (s), sizeof(d))   /* no read past the literal */
#define __dsb(x) __asm__ volatile ("dsb" ::: "memory")
#define __isb(x) __asm__ volatile ("isb" ::: "memory")
#define __dmb(x) __asm__ volatile ("dmb" ::: "memory")
#endif
#endif
