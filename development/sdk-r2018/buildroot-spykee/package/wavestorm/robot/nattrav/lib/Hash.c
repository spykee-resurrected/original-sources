/*
 * Copyright (c) 2008 by WaveStorm SAS
 * 
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Hash.h>


void Hash_SHA1_Digest(char *String, uint8 *Digest)
{
	int i;
	
	for(i=0;i<SHA1_DIGEST_SIZE;i++)
	{
		sprintf(String, "%02x", Digest[i]);
		String += 2;
	}
	
	*String = '\0';
}

static uint8 SHA1_Padding[64] =
{
	0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

// F, G, H and I are basic SHA1 functions
#define F(x, y, z) ((z) ^ ((x) & ((y) ^ (z))))
#define G(x, y, z) ((x) ^ (y) ^ (z))
#define H(x, y, z) (((x) & (y)) | ((z) & ((x) | (y))))
#define I(x, y, z) ((x) ^ (y) ^ (z))

// ROTATE_LEFT rotates x left n bits
#define ROTATE_LEFT(x, n) (((x) << (n)) | ((x) >> (32-(n))))

// W[i]
#define W(i) ( tmp=x[(i-3)&15]^x[(i-8)&15]^x[(i-14)&15]^x[i&15], (x[i&15]=ROTATE_LEFT(tmp, 1)) )  

// FF, GG, HH, and II transformations for rounds 1, 2, 3, and 4
#define FF(a, b, c, d, e, w) { \
	(e) += F ((b), (c), (d)) + (w) + (uint32)(0x5A827999); \
	(e) += ROTATE_LEFT ((a), 5); \
	(b) = ROTATE_LEFT((b), 30); \
}
#define GG(a, b, c, d, e, w) { \
	(e) += G ((b), (c), (d)) + (w) + (uint32)(0x6ED9EBA1); \
	(e) += ROTATE_LEFT ((a), 5); \
	(b) = ROTATE_LEFT((b), 30); \
}
#define HH(a, b, c, d, e, w) { \
	(e) += H ((b), (c), (d)) + (w) + (uint32)(0x8F1BBCDC); \
	(e) += ROTATE_LEFT ((a), 5); \
	(b) = ROTATE_LEFT((b), 30); \
}
#define II(a, b, c, d, e, w) { \
	(e) += I ((b), (c), (d)) + (w) + (uint32)(0xCA62C1D6); \
	(e) += ROTATE_LEFT ((a), 5); \
	(b) = ROTATE_LEFT((b), 30); \
}


/*
	Encodes input (uint32) into output (uint8). Assumes len is
	a multiple of 4.
 */
static void _Hash_SHA1_Encode(uint8 *Output, uint32 *Input, uint32 Length)
{
	uint32 i, j;
	
	for(i = 0, j = 0; j < Length; i++, j += 4)
	{
		Output[j] = (uint8) ((Input[i] >> 24) & 0xff);
		Output[j + 1] = (uint8) ((Input[i] >> 16) & 0xff);
		Output[j + 2] = (uint8) ((Input[i] >> 8) & 0xff);
		Output[j + 3] = (uint8) (Input[i] & 0xff);
	}
}


/*
	Decodes input (uint8) into output (uint32). Assumes len is
	a multiple of 4.
 */
static void _Hash_SHA1_Decode(uint32 *Output, const uint8 *Input, int Length)
{
	uint32 i, j;
	
	for(i=0, j=0; j<Length; i++, j+=4)
		Output[i] = ((uint32) Input[j + 3]) | (((uint32) Input[j + 2]) << 8) | (((uint32) Input[j + 1]) << 16) | (((uint32) Input[j]) << 24);
}


/*
	SHA1 basic transformation. Transforms state based on block.
 */
static void _Hash_SHA1_Transform(uint32 State[5], const uint8 Block[64])
{
	uint32 a = State[0], b = State[1], c = State[2];
	uint32 d = State[3], e = State[4], x[16], tmp;
	
	_Hash_SHA1_Decode(x, Block, 64);
	
	/* Round 1 */
	FF(a, b, c, d, e, x[0]);   /* 1 */
	FF(e, a, b, c, d, x[1]);   /* 2 */
	FF(d, e, a, b, c, x[2]);   /* 3 */
	FF(c, d, e, a, b, x[3]);   /* 4 */
	FF(b, c, d, e, a, x[4]);   /* 5 */
	FF(a, b, c, d, e, x[5]);   /* 6 */
	FF(e, a, b, c, d, x[6]);   /* 7 */
	FF(d, e, a, b, c, x[7]);   /* 8 */
	FF(c, d, e, a, b, x[8]);   /* 9 */
	FF(b, c, d, e, a, x[9]);   /* 10 */
	FF(a, b, c, d, e, x[10]);  /* 11 */
	FF(e, a, b, c, d, x[11]);  /* 12 */
	FF(d, e, a, b, c, x[12]);  /* 13 */
	FF(c, d, e, a, b, x[13]);  /* 14 */
	FF(b, c, d, e, a, x[14]);  /* 15 */
	FF(a, b, c, d, e, x[15]);  /* 16 */
	FF(e, a, b, c, d, W(16));  /* 17 */
	FF(d, e, a, b, c, W(17));  /* 18 */
	FF(c, d, e, a, b, W(18));  /* 19 */
	FF(b, c, d, e, a, W(19));  /* 20 */

	/* Round 2 */
	GG(a, b, c, d, e, W(20));  /* 21 */
	GG(e, a, b, c, d, W(21));  /* 22 */
	GG(d, e, a, b, c, W(22));  /* 23 */
	GG(c, d, e, a, b, W(23));  /* 24 */
	GG(b, c, d, e, a, W(24));  /* 25 */
	GG(a, b, c, d, e, W(25));  /* 26 */
	GG(e, a, b, c, d, W(26));  /* 27 */
	GG(d, e, a, b, c, W(27));  /* 28 */
	GG(c, d, e, a, b, W(28));  /* 29 */
	GG(b, c, d, e, a, W(29));  /* 30 */
	GG(a, b, c, d, e, W(30));  /* 31 */
	GG(e, a, b, c, d, W(31));  /* 32 */
	GG(d, e, a, b, c, W(32));  /* 33 */
	GG(c, d, e, a, b, W(33));  /* 34 */
	GG(b, c, d, e, a, W(34));  /* 35 */
	GG(a, b, c, d, e, W(35));  /* 36 */
	GG(e, a, b, c, d, W(36));  /* 37 */
	GG(d, e, a, b, c, W(37));  /* 38 */
	GG(c, d, e, a, b, W(38));  /* 39 */
	GG(b, c, d, e, a, W(39));  /* 40 */

	/* Round 3 */
	HH(a, b, c, d, e, W(40));  /* 41 */
	HH(e, a, b, c, d, W(41));  /* 42 */
	HH(d, e, a, b, c, W(42));  /* 43 */
	HH(c, d, e, a, b, W(43));  /* 44 */
	HH(b, c, d, e, a, W(44));  /* 45 */
	HH(a, b, c, d, e, W(45));  /* 46 */
	HH(e, a, b, c, d, W(46));  /* 47 */
	HH(d, e, a, b, c, W(47));  /* 48 */
	HH(c, d, e, a, b, W(48));  /* 49 */
	HH(b, c, d, e, a, W(49));  /* 50 */
	HH(a, b, c, d, e, W(50));  /* 51 */
	HH(e, a, b, c, d, W(51));  /* 52 */
	HH(d, e, a, b, c, W(52));  /* 53 */
	HH(c, d, e, a, b, W(53));  /* 54 */
	HH(b, c, d, e, a, W(54));  /* 55 */
	HH(a, b, c, d, e, W(55));  /* 56 */
	HH(e, a, b, c, d, W(56));  /* 57 */
	HH(d, e, a, b, c, W(57));  /* 58 */
	HH(c, d, e, a, b, W(58));  /* 59 */
	HH(b, c, d, e, a, W(59));  /* 60 */

	/* Round 4 */
	II(a, b, c, d, e, W(60));  /* 61 */
	II(e, a, b, c, d, W(61));  /* 62 */
	II(d, e, a, b, c, W(62));  /* 63 */
	II(c, d, e, a, b, W(63));  /* 64 */
	II(b, c, d, e, a, W(64));  /* 65 */
	II(a, b, c, d, e, W(65));  /* 66 */
	II(e, a, b, c, d, W(66));  /* 67 */
	II(d, e, a, b, c, W(67));  /* 68 */
	II(c, d, e, a, b, W(68));  /* 69 */
	II(b, c, d, e, a, W(69));  /* 70 */
	II(a, b, c, d, e, W(70));  /* 71 */
	II(e, a, b, c, d, W(71));  /* 72 */
	II(d, e, a, b, c, W(72));  /* 73 */
	II(c, d, e, a, b, W(73));  /* 74 */
	II(b, c, d, e, a, W(74));  /* 75 */
	II(a, b, c, d, e, W(75));  /* 76 */
	II(e, a, b, c, d, W(76));  /* 77 */
	II(d, e, a, b, c, W(77));  /* 78 */
	II(c, d, e, a, b, W(78));  /* 79 */
	II(b, c, d, e, a, W(79));  /* 80 */

	State[0] += a;
	State[1] += b;
	State[2] += c;
	State[3] += d;
	State[4] += e;
	
	/* Zeroize sensitive information. */
	memset((uint8*)x, 0, sizeof(x));
}


void Hash_SHA1_Init(THashSHA1 *Ctx)
{
	Ctx->Count[0] = Ctx->Count[1] = 0;
	
	// Load magic initialization constants
	Ctx->State[0] = 0x67452301;
	Ctx->State[1] = 0xefcdab89;
	Ctx->State[2] = 0x98badcfe;
	Ctx->State[3] = 0x10325476;
	Ctx->State[4] = 0xc3d2e1f0;
}


void Hash_SHA1_Update(THashSHA1 *Ctx, const uint8 *Buffer, int lBuffer)
{
	uint32 i, Index, PartLength;
	
	// Compute number of bytes mod 64
	Index = (uint32)((Ctx->Count[0] >> 3) & 0x3F);
	
	// Update number of bits
	if((Ctx->Count[0] += ((uint32)lBuffer << 3)) < ((uint32)lBuffer << 3))
		Ctx->Count[1]++;
	Ctx->Count[1] += ((uint32)lBuffer >> 29);
	
	PartLength = 64 - Index;
	
	// Transform as many times as possible
	if(lBuffer >= PartLength)
	{
		memcpy((uint8*) & Ctx->Buffer[Index], (uint8*)Buffer, PartLength);
		_Hash_SHA1_Transform(Ctx->State, Ctx->Buffer);
		
		for(i = PartLength; i + 63 < lBuffer; i += 64)
			_Hash_SHA1_Transform(Ctx->State, &Buffer[i]);
		
		Index = 0;
	}
	else
		i = 0;
	
	// Buffer remaining input
	memcpy((uint8*)&Ctx->Buffer[Index], (uint8*)&Buffer[i], lBuffer - i);
}


void Hash_SHA1_Final(uint8 Digest[SHA1_DIGEST_SIZE], THashSHA1 *Ctx)
{
	uint8 Bits[8];
	uint32 Index, PadLength;
	
	// Save number of bits
	Bits[7] = Ctx->Count[0] & 0xFF;
	Bits[6] = (Ctx->Count[0] >> 8) & 0xFF;
	Bits[5] = (Ctx->Count[0] >> 16) & 0xFF;
	Bits[4] = (Ctx->Count[0] >> 24) & 0xFF;
	Bits[3] = Ctx->Count[1] & 0xFF;
	Bits[2] = (Ctx->Count[1] >> 8) & 0xFF;
	Bits[1] = (Ctx->Count[1] >> 16) & 0xFF;
	Bits[0] = (Ctx->Count[1] >> 24) & 0xFF;
	
	// Pad out to 56 mod 64
	Index = (uint32)((Ctx->Count[0] >> 3) & 0x3f);
	PadLength = (Index < 56) ? (56 - Index) : (120 - Index);
	Hash_SHA1_Update(Ctx, SHA1_Padding, PadLength);
	
	// Append length (before padding)
	Hash_SHA1_Update(Ctx, Bits, 8);
	
	// Store state in digest
	_Hash_SHA1_Encode(Digest, Ctx->State, SHA1_DIGEST_SIZE);
	
	// Zeroize sensitive information
	memset((uint8*)Ctx, 0, sizeof(*Ctx));
}



/*
 * DJBX33A (Daniel J. Bernstein, Times 33 with Addition)
 *
 * This is Daniel J. Bernstein's popular `times 33' hash function as
 * posted by him years ago on comp.lang.c. It basically uses a function
 * like ``hash(i) = hash(i-1) * 33 + string[i]''. This is one of the
 * best hashing functions for strings. Because it is both computed very
 * fast and distributes very well.
 *
 * The magic of the number 33, i.e. why it works better than many other
 * constants, prime or not, has never been adequately explained by
 * anyone. So I try an own RSE-explanation: if one experimentally tests
 * all multipliers between 1 and 256 (as I did it) one detects that
 * even numbers are not useable at all. The remaining 128 odd numbers
 * (except for the number 1) work more or less all equally well. They
 * all distribute in an acceptable way and this way fill a hash table
 * with an average percent of approx. 86%.
 *
 * If one compares the Chi/2 values resulting of the various
 * multipliers, the 33 not even has the best value. But the 33 and a
 * few other equally good values like 17, 31, 63, 127 and 129 have
 * nevertheless a great advantage over the remaining values in the large
 * set of possible multipliers: their multiply operation can be replaced
 * by a faster operation based on just one bit-wise shift plus either a
 * single addition or subtraction operation. And because a hash function
 * has to both distribute good and has to be very fast to compute, those
 * few values should be preferred and seems to be also the reason why
 * Daniel J. Bernstein also preferred it.
 */

uint32 Hash_DJBX33A(uint8 *Key, int lKey)
{
	uint32 Hash = 5381;
	
	/* the hash unrolled eight times */
	for(;lKey>=8;lKey-=8)
	{
		Hash = ((Hash << 5) + Hash) + *Key++;
		Hash = ((Hash << 5) + Hash) + *Key++;
		Hash = ((Hash << 5) + Hash) + *Key++;
		Hash = ((Hash << 5) + Hash) + *Key++;
		Hash = ((Hash << 5) + Hash) + *Key++;
		Hash = ((Hash << 5) + Hash) + *Key++;
		Hash = ((Hash << 5) + Hash) + *Key++;
		Hash = ((Hash << 5) + Hash) + *Key++;
	}
	switch(lKey)
	{
		case 7: Hash = ((Hash << 5) + Hash) + *Key++; /* fallthrough... */
		case 6: Hash = ((Hash << 5) + Hash) + *Key++; /* fallthrough... */
		case 5: Hash = ((Hash << 5) + Hash) + *Key++; /* fallthrough... */
		case 4: Hash = ((Hash << 5) + Hash) + *Key++; /* fallthrough... */
		case 3: Hash = ((Hash << 5) + Hash) + *Key++; /* fallthrough... */
		case 2: Hash = ((Hash << 5) + Hash) + *Key++; /* fallthrough... */
		case 1: Hash = ((Hash << 5) + Hash) + *Key++; break;
		default: /* case 0: */ break;
	}
	return Hash;
}

/*
 * BJDDJ (Bob Jenkins, Dr. Dobbs Journal)
 *
 * This is a very complex but also very good hashing function, as
 * proposed in the March'97 issue of Dr. Dobbs Journal (DDJ) by Bob
 * Jenkins (see http://burtleburtle.net/bob/hash/doobs.html for online
 * version). He showed in his texts, that his hash function has both
 * very good distribution and performance and my own hash function
 * comparison confirmed this, too. The only difference to the original
 * function of B.J. here is that my version doesn't provide the `level'
 * (= previous hash) argument for consistency reasons with the other
 * hash functions (i.e. same function signature). It can be definitely
 * recommended as a very good general purpose hashing function.
 */

uint32 Hash_BJDDJ(uint8 *Key, int lKey)
{
	uint32 a,b,c,Length;
	
	/* some abbreviations */
#define mix(a,b,c) { \
		a -= b; a -= c; a ^= (c>>13); \
		b -= c; b -= a; b ^= (a<< 8); \
		c -= a; c -= b; c ^= (b>>13); \
		a -= b; a -= c; a ^= (c>>12); \
		b -= c; b -= a; b ^= (a<<16); \
		c -= a; c -= b; c ^= (b>> 5); \
		a -= b; a -= c; a ^= (c>> 3); \
		b -= c; b -= a; b ^= (a<<10); \
		c -= a; c -= b; c ^= (b>>15); \
	}
	
	/* setup the internal state */
	Length = lKey;
	a = b = 0x9e3779b9;  /* the golden ratio; an arbitrary value */
	c = 0;
	
	/* handle most of the key */
	while(Length >= 12)
	{
		a += (Key[0] +((uint32)Key[1]<<8) +((uint32)Key[ 2]<<16) +((uint32)Key[ 3]<<24));
		b += (Key[4] +((uint32)Key[5]<<8) +((uint32)Key[ 6]<<16) +((uint32)Key[ 7]<<24));
		c += (Key[8] +((uint32)Key[9]<<8) +((uint32)Key[10]<<16) +((uint32)Key[11]<<24));
		mix(a,b,c);
		Key += 12; Length -= 12;
	}
	
	/* handle the last 11 bytes */
	c += lKey;
	switch(Length)
	{
		/* all the case statements fall through */
		case 11: c += ((uint32)Key[10]<<24);
		case 10: c += ((uint32)Key[ 9]<<16);
		case 9 : c += ((uint32)Key[ 8]<< 8);
		/* the first byte of c is reserved for the length */
		case 8 : b += ((uint32)Key[ 7]<<24);
		case 7 : b += ((uint32)Key[ 6]<<16);
		case 6 : b += ((uint32)Key[ 5]<< 8);
		case 5 : b += Key[4];
		case 4 : a += ((uint32)Key[ 3]<<24);
		case 3 : a += ((uint32)Key[ 2]<<16);
		case 2 : a += ((uint32)Key[ 1]<< 8);
		case 1 : a += Key[0];
		/* case 0: nothing left to add */
	}
	mix(a,b,c);
	
	/* delete abbreviations */
#undef mix
	
	/* report the result */
	return c;
}

/*
 * MACRC32 (Mark Adler, Cyclic Redundancy Check 32-Bit)
 *
 * This hash function is based on the good old CRC-32 (Cyclic Redundancy
 * Check with 32 Bit) algorithm as invented by Mark Adler. It is one
 * of the hash functions with medium performance but with very good
 * distribution. So it can be considered as a rock solid general purpose
 * hash function. It should be used if good distribution is more
 * important than high performance.
 */

uint32 Hash_CRC32(uint8 *Key, int lKey)
{
	/* the CRC-32 table */
	static uint32 CRC32Array[256] = {
		0x00000000L, 0x77073096L, 0xee0e612cL, 0x990951baL, 0x076dc419L,
		0x706af48fL, 0xe963a535L, 0x9e6495a3L, 0x0edb8832L, 0x79dcb8a4L,
		0xe0d5e91eL, 0x97d2d988L, 0x09b64c2bL, 0x7eb17cbdL, 0xe7b82d07L,
		0x90bf1d91L, 0x1db71064L, 0x6ab020f2L, 0xf3b97148L, 0x84be41deL,
		0x1adad47dL, 0x6ddde4ebL, 0xf4d4b551L, 0x83d385c7L, 0x136c9856L,
		0x646ba8c0L, 0xfd62f97aL, 0x8a65c9ecL, 0x14015c4fL, 0x63066cd9L,
		0xfa0f3d63L, 0x8d080df5L, 0x3b6e20c8L, 0x4c69105eL, 0xd56041e4L,
		0xa2677172L, 0x3c03e4d1L, 0x4b04d447L, 0xd20d85fdL, 0xa50ab56bL,
		0x35b5a8faL, 0x42b2986cL, 0xdbbbc9d6L, 0xacbcf940L, 0x32d86ce3L,
		0x45df5c75L, 0xdcd60dcfL, 0xabd13d59L, 0x26d930acL, 0x51de003aL,
		0xc8d75180L, 0xbfd06116L, 0x21b4f4b5L, 0x56b3c423L, 0xcfba9599L,
		0xb8bda50fL, 0x2802b89eL, 0x5f058808L, 0xc60cd9b2L, 0xb10be924L,
		0x2f6f7c87L, 0x58684c11L, 0xc1611dabL, 0xb6662d3dL, 0x76dc4190L,
		0x01db7106L, 0x98d220bcL, 0xefd5102aL, 0x71b18589L, 0x06b6b51fL,
		0x9fbfe4a5L, 0xe8b8d433L, 0x7807c9a2L, 0x0f00f934L, 0x9609a88eL,
		0xe10e9818L, 0x7f6a0dbbL, 0x086d3d2dL, 0x91646c97L, 0xe6635c01L,
		0x6b6b51f4L, 0x1c6c6162L, 0x856530d8L, 0xf262004eL, 0x6c0695edL,
		0x1b01a57bL, 0x8208f4c1L, 0xf50fc457L, 0x65b0d9c6L, 0x12b7e950L,
		0x8bbeb8eaL, 0xfcb9887cL, 0x62dd1ddfL, 0x15da2d49L, 0x8cd37cf3L,
		0xfbd44c65L, 0x4db26158L, 0x3ab551ceL, 0xa3bc0074L, 0xd4bb30e2L,
		0x4adfa541L, 0x3dd895d7L, 0xa4d1c46dL, 0xd3d6f4fbL, 0x4369e96aL,
		0x346ed9fcL, 0xad678846L, 0xda60b8d0L, 0x44042d73L, 0x33031de5L,
		0xaa0a4c5fL, 0xdd0d7cc9L, 0x5005713cL, 0x270241aaL, 0xbe0b1010L,
		0xc90c2086L, 0x5768b525L, 0x206f85b3L, 0xb966d409L, 0xce61e49fL,
		0x5edef90eL, 0x29d9c998L, 0xb0d09822L, 0xc7d7a8b4L, 0x59b33d17L,
		0x2eb40d81L, 0xb7bd5c3bL, 0xc0ba6cadL, 0xedb88320L, 0x9abfb3b6L,
		0x03b6e20cL, 0x74b1d29aL, 0xead54739L, 0x9dd277afL, 0x04db2615L,
		0x73dc1683L, 0xe3630b12L, 0x94643b84L, 0x0d6d6a3eL, 0x7a6a5aa8L,
		0xe40ecf0bL, 0x9309ff9dL, 0x0a00ae27L, 0x7d079eb1L, 0xf00f9344L,
		0x8708a3d2L, 0x1e01f268L, 0x6906c2feL, 0xf762575dL, 0x806567cbL,
		0x196c3671L, 0x6e6b06e7L, 0xfed41b76L, 0x89d32be0L, 0x10da7a5aL,
		0x67dd4accL, 0xf9b9df6fL, 0x8ebeeff9L, 0x17b7be43L, 0x60b08ed5L,
		0xd6d6a3e8L, 0xa1d1937eL, 0x38d8c2c4L, 0x4fdff252L, 0xd1bb67f1L,
		0xa6bc5767L, 0x3fb506ddL, 0x48b2364bL, 0xd80d2bdaL, 0xaf0a1b4cL,
		0x36034af6L, 0x41047a60L, 0xdf60efc3L, 0xa867df55L, 0x316e8eefL,
		0x4669be79L, 0xcb61b38cL, 0xbc66831aL, 0x256fd2a0L, 0x5268e236L,
		0xcc0c7795L, 0xbb0b4703L, 0x220216b9L, 0x5505262fL, 0xc5ba3bbeL,
		0xb2bd0b28L, 0x2bb45a92L, 0x5cb36a04L, 0xc2d7ffa7L, 0xb5d0cf31L,
		0x2cd99e8bL, 0x5bdeae1dL, 0x9b64c2b0L, 0xec63f226L, 0x756aa39cL,
		0x026d930aL, 0x9c0906a9L, 0xeb0e363fL, 0x72076785L, 0x05005713L,
		0x95bf4a82L, 0xe2b87a14L, 0x7bb12baeL, 0x0cb61b38L, 0x92d28e9bL,
		0xe5d5be0dL, 0x7cdcefb7L, 0x0bdbdf21L, 0x86d3d2d4L, 0xf1d4e242L,
		0x68ddb3f8L, 0x1fda836eL, 0x81be16cdL, 0xf6b9265bL, 0x6fb077e1L,
		0x18b74777L, 0x88085ae6L, 0xff0f6a70L, 0x66063bcaL, 0x11010b5cL,
		0x8f659effL, 0xf862ae69L, 0x616bffd3L, 0x166ccf45L, 0xa00ae278L,
		0xd70dd2eeL, 0x4e048354L, 0x3903b3c2L, 0xa7672661L, 0xd06016f7L,
		0x4969474dL, 0x3e6e77dbL, 0xaed16a4aL, 0xd9d65adcL, 0x40df0b66L,
		0x37d83bf0L, 0xa9bcae53L, 0xdebb9ec5L, 0x47b2cf7fL, 0x30b5ffe9L,
		0xbdbdf21cL, 0xcabac28aL, 0x53b39330L, 0x24b4a3a6L, 0xbad03605L,
		0xcdd70693L, 0x54de5729L, 0x23d967bfL, 0xb3667a2eL, 0xc4614ab8L,
		0x5d681b02L, 0x2a6f2b94L, 0xb40bbe37L, 0xc30c8ea1L, 0x5a05df1bL,
		0x2d02ef8dL
	};
	uint32 Hash;
	
	/* compute hash with the help of the table */
	Hash = 0xffffffff;
	while(lKey-->0)
		Hash = CRC32Array[(Hash ^ *Key++) & 0xff] ^ (Hash >> 8);
	Hash ^= 0xffffffff;
	
	/* return the calculated hash value */
	return Hash;
}

uint32 Hash_SQLITE(uint8 *Key, int lKey)
{
	uint32 Hash;
	
	Hash = 0;
	while(lKey-- > 0)
	{
		Hash = (Hash<<3) ^ Hash ^ (*Key);
		Key++;
	}
	return Hash & 0x7fffffff;
}


THashTable *HashTable_Create(int Modulo, int StringOffset, int lStringOffset, Hash_Callback Callback)
{
	THashTable *HashTable;
	
	if(Modulo <= 0 || StringOffset == lStringOffset || !Callback)
		return NULL;
	
	HashTable = malloc(sizeof(THashTable));
	memset(HashTable, 0, sizeof(THashTable));
	
	HashTable->Hash = malloc(Modulo * sizeof(THashTableRow));
	memset(HashTable->Hash, 0, Modulo * sizeof(THashTableRow));
	
	HashTable->Modulo = Modulo;
	HashTable->StringOffset = StringOffset;
	HashTable->lStringOffset = lStringOffset;
	HashTable->Callback = Callback;
	
	return HashTable;
}

void HashTable_Destroy(THashTable *HashTable, HashTable_DestroyDataCallback DestroyCallback)
{
	int i,j;
	
	if(HashTable)
	{
		if(HashTable->Hash)
		{
			THashTableRow *Row;
			
			for(i=0;i<HashTable->Modulo;i++)
			{
				Row = &HashTable->Hash[i];
				
				for(j=0;j<Row->nData;j++)
				{
					if(DestroyCallback)
						DestroyCallback(Row->Data[j]);
				}
			}
			free(HashTable->Hash);
		}
		free(HashTable);
	}
}

int HashTable_Add(THashTable *HashTable, void *Data)
{
	char *String;
	int lString, nData;
	uint32 iHash;
	THashTableRow *Row;
	
	
	if(!HashTable || !Data)
		return 0;
	
	memcpy(&String, Data + HashTable->StringOffset, 4);
	memcpy(&lString, Data + HashTable->lStringOffset, 4);
	
	iHash = HashTable->Callback((uint8*)String, lString);
	iHash = iHash % HashTable->Modulo;
	
	Row = &HashTable->Hash[iHash];
	
	nData = Row->nData;
	Row->Data = realloc(Row->Data, (nData + 1) * sizeof(void*));
	Row->Data[nData] = Data;
	Row->nData++;
	HashTable->nItems++;
	
	//printf("adding [%s](%d)->(%u)\n", String, lString, iHash);
	
	return 1;
}

int HashTable_Delete(THashTable *HashTable, char *String, int lString, HashTable_DestroyDataCallback DestroyCallback)
{
	char *StringFound;
	int i, j, lStringFound, nData;
	uint32 iHash;
	THashTableRow *Row;
	
	
	if(!HashTable || !String)
		return 0;
	
	iHash = HashTable->Callback((uint8*)String, lString);
	iHash = iHash % HashTable->Modulo;
	
	Row = &HashTable->Hash[iHash];
	
	nData = Row->nData;
	for(i=0;i<nData;i++)
	{
		memcpy(&StringFound, Row->Data[i] + HashTable->StringOffset, 4);
		memcpy(&lStringFound, Row->Data[i] + HashTable->lStringOffset, 4);
		
		if(lStringFound != lString)
			continue;
		
		if(memcmp(StringFound, String, lString) != 0)
			continue;
		
		// delete element
		if(DestroyCallback)
			DestroyCallback(Row->Data[i]);
		// shift down
		for(j=i;j+1<nData;j++)
			Row->Data[j] = Row->Data[j + 1];
		// reduce memory
		Row->Data = realloc(Row->Data, (nData - 1) * sizeof(void*));
		Row->nData--;
		return 1;
	}
	return 0;
}

void * HashTable_Search(THashTable *HashTable, char *String, int lString)
{
	char *StringFound;
	int i, lStringFound, nData;
	uint32 iHash;
	THashTableRow *Row;
	
	
	if(!HashTable || !String)
		return NULL;
	
	iHash = HashTable->Callback((uint8*)String, lString);
	iHash = iHash % HashTable->Modulo;
	
	Row = &HashTable->Hash[iHash];
	
	nData = Row->nData;
	for(i=0;i<nData;i++)
	{
		memcpy(&StringFound, Row->Data[i] + HashTable->StringOffset, 4);
		memcpy(&lStringFound, Row->Data[i] + HashTable->lStringOffset, 4);
		
		if(lStringFound != lString)
			continue;
		
		if(memcmp(StringFound, String, lString) != 0)
			continue;
		
		return Row->Data[i];
	}
	return NULL;
}

void *HashTable_First(THashTable *HashTable)
{
	THashTableRow *Row;
	int i, j;
	
	if(!HashTable)
		return NULL;
	
	HashTable->iCursor = 0;
	HashTable->jCursor = 0;
	
	
	for(i=0;i<HashTable->Modulo;i++)
	{
		Row = &HashTable->Hash[i];
		
		for(j=0;j<Row->nData;j++)
		{
			if(Row->Data[j])
			{
				HashTable->iCursor = i;
				HashTable->jCursor = j;
				return Row->Data[j];
			}
		}
	}
	return NULL;
}

void *HashTable_Next(THashTable *HashTable)
{
	THashTableRow *Row;
	int i,j;
	
	if(!HashTable)
		return NULL;
	
	j = HashTable->jCursor + 1;
	for(i=HashTable->iCursor;i<HashTable->Modulo;i++)
	{
		Row = &HashTable->Hash[i];
		
		for(;j<Row->nData;j++)
		{
			if(Row->Data[j])
			{
				HashTable->iCursor = i;
				HashTable->jCursor = j;
				return Row->Data[j];
			}
		}
		j = 0;
	}
	return NULL;
}

void HashTable_Dump(THashTable *HashTable)
{
	printf("*** HashTable dump ***\n");
	if(!HashTable)
	{
		printf("<empty>\n");
	}
	else
	{
		THashTableRow *Row;
		int i,j,lString;
		char *String;
		void *Data;
		
		printf("Modulo: %d\n", HashTable->Modulo);
		printf("StringOffset: %d\n", HashTable->StringOffset);
		printf("lStringOffset: %d\n", HashTable->lStringOffset);
		printf("nItems: %d\n", HashTable->nItems);
		
		for(i=0;i<HashTable->Modulo;i++)
		{
			Row = &HashTable->Hash[i];
			printf("  row %d: %d elements\n", i, Row->nData);
			
			for(j=0;j<Row->nData;j++)
			{
				Data = Row->Data[j];
				memcpy(&String, Data + HashTable->StringOffset, 4);
				memcpy(&lString, Data + HashTable->lStringOffset, 4);
				printf("    %d: [%s](%d)\n", j, String, lString);
			}
		}
	}
	printf("*** HashTable dump ***\n");
}

static uint32 iSqrt(uint32 x)
{
	static const uint8 sqq_table[] = {
		0,  16,  22,  27,  32,  35,  39,  42,  45,  48,  50,  53,  55,  57,
		59,  61,  64,  65,  67,  69,  71,  73,  75,  76,  78,  80,  81,  83,
		84,  86,  87,  89,  90,  91,  93,  94,  96,  97,  98,  99, 101, 102,
		103, 104, 106, 107, 108, 109, 110, 112, 113, 114, 115, 116, 117, 118,
		119, 120, 121, 122, 123, 124, 125, 126, 128, 128, 129, 130, 131, 132,
		133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 144, 145,
		146, 147, 148, 149, 150, 150, 151, 152, 153, 154, 155, 155, 156, 157,
		158, 159, 160, 160, 161, 162, 163, 163, 164, 165, 166, 167, 167, 168,
		169, 170, 170, 171, 172, 173, 173, 174, 175, 176, 176, 177, 178, 178,
		179, 180, 181, 181, 182, 183, 183, 184, 185, 185, 186, 187, 187, 188,
		189, 189, 190, 191, 192, 192, 193, 193, 194, 195, 195, 196, 197, 197,
		198, 199, 199, 200, 201, 201, 202, 203, 203, 204, 204, 205, 206, 206,
		207, 208, 208, 209, 209, 210, 211, 211, 212, 212, 213, 214, 214, 215,
		215, 216, 217, 217, 218, 218, 219, 219, 220, 221, 221, 222, 222, 223,
		224, 224, 225, 225, 226, 226, 227, 227, 228, 229, 229, 230, 230, 231,
		231, 232, 232, 233, 234, 234, 235, 235, 236, 236, 237, 237, 238, 238,
		239, 240, 240, 241, 241, 242, 242, 243, 243, 244, 244, 245, 245, 246,
		246, 247, 247, 248, 248, 249, 249, 250, 250, 251, 251, 252, 252, 253,
		253, 254, 254, 255};
	unsigned long xn;
	
	if(x >= 0x10000)
	{
		if(x >= 0x1000000)
		{
			if(x >= 0x10000000)
			{
				if (x >= 0x40000000)
				{
					if (x >= 65535UL*65535UL)
						return 65535;
					xn = sqq_table[x>>24] << 8;
				}
				else
				{
					xn = sqq_table[x>>22] << 7;
				}
			}
			else
			{
				if(x >= 0x4000000)
					xn = sqq_table[x>>20] << 6;
				else
					xn = sqq_table[x>>18] << 5;
			}
		}
		else
		{
			if(x >= 0x100000)
			{
				if(x >= 0x400000)
					xn = sqq_table[x>>16] << 4;
				else
					xn = sqq_table[x>>14] << 3;
			}
			else
			{
				if(x >= 0x40000)
					xn = sqq_table[x>>12] << 2;
				else
					xn = sqq_table[x>>10] << 1;
			}
			goto nr1;
		}
	}
	else
	{
		if(x >= 0x100)
		{
			if(x >= 0x1000)
				if(x >= 0x4000)
					xn = (sqq_table[x>>8] >> 0) + 1;
				else
					xn = (sqq_table[x>>6] >> 1) + 1;
			else
				if(x >= 0x400)
					xn = (sqq_table[x>>4] >> 2) + 1;
			else
					xn = (sqq_table[x>>2] >> 3) + 1;
			
			goto adj;
		}
		else
			return sqq_table[x] >> 4;
	}
	
	/* Run two iterations of the standard convergence formula */
	
	xn = (xn + 1 + x / xn) / 2;
	nr1:
	xn = (xn + 1 + x / xn) / 2;
	adj:
	
	if(xn * xn > x) /* Correct rounding if necessary */
		xn--;
	
	return xn;
}

void HashTable_Statistics(THashTable *HashTable)
{
	printf("*** HashTable statistics ***\n");
	if(!HashTable)
	{
		printf("<empty>\n");
	}
	else
	{
		THashTableRow *Row;
		int i, MeanItems, Var;
		
		
		printf("Modulo: %d\n", HashTable->Modulo);
		printf("nItems: %d\n", HashTable->nItems);
		
		MeanItems = HashTable->nItems / HashTable->Modulo;
		printf("Items/Index: %d\n", MeanItems);
		
		Var = 0;
		for(i=0;i<HashTable->Modulo;i++)
		{
			Row = &HashTable->Hash[i];
			if(Row->nData > MeanItems)
			{
				printf("  row %d: %d elements, +%d\n", i, Row->nData, Row->nData - MeanItems);
				Var += (Row->nData - MeanItems) * (Row->nData - MeanItems);
			}
			else if(Row->nData < MeanItems)
			{
				printf("  row %d: %d elements, -%d\n", i, Row->nData, MeanItems - Row->nData);
				Var += (MeanItems - Row->nData) * (MeanItems - Row->nData);
			}
			else
			{
				printf("  row %d: %d elements, =0\n", i, Row->nData);
			}
		}
		Var = iSqrt(Var / HashTable->Modulo);
		
		printf("std: %d (%d%%)\n", Var, (100*Var)/MeanItems);
		
	}
	printf("*** HashTable statistics ***\n");
}
