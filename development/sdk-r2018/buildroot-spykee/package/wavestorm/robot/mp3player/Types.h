#ifndef _INC_TYPES_H_
#define _INC_TYPES_H_

//#pragma GCC system_header
//#ifdef __MINGW32__

//typedef int				BOOL;
typedef unsigned long long int	uint64;
typedef unsigned int			uint32;
typedef unsigned short			uint16;
typedef unsigned char			uint8;
typedef signed long long int	int64;
typedef signed int				int32;
typedef signed short			int16;
typedef signed char				int8;

#ifndef PACKED
#define PACKED __attribute__((packed))
#endif

#ifndef EMBEDDED
#ifdef DEBUG
#include <debug/memwatch.h>
#endif
#endif

#endif
