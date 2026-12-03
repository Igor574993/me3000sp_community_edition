/* include/me3k/as_built.h - ME3K_AS_BUILT: a second name for a function, declared with the types one
 * C file was built with before the prototypes were moved into the include/me3k headers.
 *
 * Until then every C file declared the functions it called itself, and a few of those
 * declarations did not match the definition (a result taken as uint8_t from a function defined
 * returning int, a length passed as uint16_t to a uint8_t parameter, ...). The compiler generates the caller's
 * code from the caller's view, so replacing such a declaration by the header prototype changes the
 * machine code of that caller (an added or dropped uxtb / uxth, a signed instead of an unsigned
 * compare). To keep the image byte-identical, these files call the function through an alias with
 * their old view instead:
 *
 *     ME3K_AS_BUILT(uint8_t, I2cEe_ReadByte_u8, I2cEe_ReadByte, (void));
 *
 * declares I2cEe_ReadByte_u8 as returning uint8_t; the calls go to the symbol I2cEe_ReadByte (a GCC
 * asm label, no code, no extra symbol). The values passed are the same in both views (the
 * functions return 0..255, the lengths fit the narrower type). Each use names the definition's
 * types in a comment. To remove one: call the function by its own name and check the image (the
 * change is then a few instructions in that caller). */
#ifndef ME3K_AS_BUILT_H
#define ME3K_AS_BUILT_H

#define ME3K_AS_BUILT(ret, alias, function, params)   extern ret alias params __asm__(#function)

/* The same for data: another name for the object 'object', declared with the type (or alignment)
 * a file was built with, e.g. ME3K_AS_BUILT_DATA(StateFlagsAlign1_t, g_stateFlagsAlign1, g_stateFlags). */
#define ME3K_AS_BUILT_DATA(type, alias, object)   extern type alias __asm__(#object)

#endif
