#ifndef DATA_TYPES_H
#define DATA_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

/* bte uses different types so we will respect them here */

typedef unsigned char UINT8;
typedef unsigned short UINT16;
#ifdef TARGET_PC
/* Windows' own headers already define UINT32/INT32 as unsigned/signed int;
 * `long` is a different type even though it is also 32 bits here. */
typedef unsigned int UINT32;
typedef signed int INT32;
#else
typedef unsigned long UINT32;
typedef signed long INT32;
#endif
typedef signed char INT8;
typedef signed short INT16;
typedef unsigned char BOOLEAN;

typedef unsigned char UBYTE;

#ifdef __cplusplus
}
#endif

#endif  // DATA_TYPES_H
