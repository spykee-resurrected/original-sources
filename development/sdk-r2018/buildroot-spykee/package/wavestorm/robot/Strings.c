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

#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>
#include <unistd.h>

#include <Strings.h>

/*
	Base 64 functions
*/

/* table originale */
static const char Base64_Table[] =
{
	'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
	'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
	'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
	'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
	'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '+', '/', '\0'
};
static const char Base64_Pad = '=';
static short Base64_rTable[256];
static int Base64InitOK = 0;

static void String_Base64Init(void)
{
	BYTE c;
	int i;
	
	for(i=0;i<256;i++)
		Base64_rTable[i] = -1;
	
	for(i=0;i<64;i++)
	{
		c = (BYTE)Base64_Table[i];
		Base64_rTable[c] = i;
	}
}

BYTE * String_Base64Encode(BYTE *String, int Size, int *ReturnSize)
{
	const BYTE *StrIn = String;
	BYTE *pStr;
	BYTE *StrOut;
	
	if((Size + 2) < 0 || ((Size + 2) / 3) >= (1 << (sizeof(int) * 8 - 2)))
	{
		if (ReturnSize)
			*ReturnSize = 0;
		return NULL;
	}
	
	StrOut = (BYTE*)malloc(1 + ((Size + 2) / 3) * 4 * sizeof(char));
	pStr = StrOut;
	
	while(Size > 2)
	{
		/* keep going until we have less than 24 bits */
		*pStr++ = Base64_Table[StrIn[0] >> 2];
		*pStr++ = Base64_Table[((StrIn[0] & 0x03) << 4) + (StrIn[1] >> 4)];
		*pStr++ = Base64_Table[((StrIn[1] & 0x0f) << 2) + (StrIn[2] >> 6)];
		*pStr++ = Base64_Table[StrIn[2] & 0x3f];

		StrIn += 3;
		Size -= 3; /* we just handle 3 octets of data */
	}
	
	/* now deal with the tail end of things */
	if(Size != 0)
	{
		*pStr++ = Base64_Table[StrIn[0] >> 2];
		if(Size > 1)
		{
			*pStr++ = Base64_Table[((StrIn[0] & 0x03) << 4) + (StrIn[1] >> 4)];
			*pStr++ = Base64_Table[(StrIn[1] & 0x0f) << 2];
			*pStr++ = Base64_Pad;
		}
		else
		{
			*pStr++ = Base64_Table[(StrIn[0] & 0x03) << 4];
			*pStr++ = Base64_Pad;
			*pStr++ = Base64_Pad;
		}
	}
	if (ReturnSize)
		*ReturnSize = (int)(pStr - StrOut);
	*pStr = '\0';
	
	return StrOut;
}

/* as above, but backwards. :) */
BYTE *String_Base64Decode(BYTE *String, int Size, int *ReturnSize)
{
	const BYTE *StrIn = String;
	int ch, i = 0, j = 0, k;
	/* this sucks for threaded environments */
	BYTE *StrOut;
	
	if(!Base64InitOK)
	{
		String_Base64Init();
		Base64InitOK = 1;
	}
	
	StrOut = (BYTE *)malloc(Size + 1);
	
	/* run through the whole string, converting as we go */
	while((ch = *StrIn++) != '\0' && Size-- > 0)
	{
		if (ch == Base64_Pad)
			break;
		
	    /* When Base64 gets POSTed, all pluses are interpreted as spaces.
		   This line changes them back.  It's not exactly the Base64 spec,
		   but it is completely compatible with it (the spec says that
		   spaces are invalid).  This will also save many people considerable
		   headache.  - Turadg Aleahmad <turadg@wise.berkeley.edu>
	    */

		if(ch == ' ')
			ch = '+'; 
		
		ch = Base64_rTable[ch];
		if(ch < 0)
			continue;
		
		switch(i % 4)
		{
			case 0:
				StrOut[j] = ch << 2;
				break;
			case 1:
				StrOut[j++] |= ch >> 4;
				StrOut[j] = (ch & 0x0f) << 4;
				break;
			case 2:
				StrOut[j++] |= ch >>2;
				StrOut[j] = (ch & 0x03) << 6;
				break;
			case 3:
				StrOut[j++] |= ch;
				break;
		}
		i++;
	}
	
	k = j;
	/* mop things up if we ended on a boundary */
	if(ch == Base64_Pad)
	{
		switch(i % 4)
		{
			case 1:
				free(StrOut);
				return NULL;
			case 2:
				k++;
			case 3:
				StrOut[k++] = 0;
		}
	}
	if(ReturnSize)
		*ReturnSize = j;
	StrOut[j] = '\0';
	return StrOut;
}

#if 0
/* table perso, + robuste (nvram, html, etc) */
static const char Base64_Table[] =
{
	'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
	'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
	'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
	'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
	'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '-', '.', '\0'
};
static const char Base64_Pad = '*';
#endif


/*
	URL operations
*/

#define HEXDIGIT(x) (((x) <= '9') ? (x) - '0' : ((x) & 7) + 9)
#define HEX_ESC_CHAR	'%'

/* same as String_URLEncode used with HEX_ESC_CHAR */
int String_URLEncode(char *From, char *To, int Length)
{
	char c;
	int x, x1, x2, iTo;
	char *Char2Hex = "0123456789ABCDEF";
	
	iTo = 0;
	while((c = *From++) != 0)
	{
		if(isalnum(c))
		{
			if(iTo+1 >= Length)
			{
				*To = 0;
				return 0;
			}
			*To++ = c;
			iTo++;
		}
		else
		{
			if(iTo+3 >= Length)
			{
				*To = 0;
				return 0;
			}
			*To++ = HEX_ESC_CHAR;
			x = (int)(BYTE)c;
			x1 = (x>>4);
			x2 = x & 0x0000000f;
			
			*To++ = Char2Hex[x1];
			*To++ = Char2Hex[x2];
			iTo+=3;
		}
	}
	*To = 0;
	return 1;
}

int String_URLDecode(char *From, char *To, int Length)
{
	char c;
	int x1, x2, iTo;
	
	iTo = 0;
	while((c = *From++) != 0)
	{
		if(iTo+1 >= Length)
		{
			*To = 0;
			return 0;
		}
		if(c == HEX_ESC_CHAR)
		{
			x1 = *From++;
			if(!isxdigit(x1))
				return 0;
			x2 = *From++;
			if(!isxdigit(x2))
				return 0;
			*To++ = (HEXDIGIT(x1) << 4) + HEXDIGIT(x2);
		}
		else
		{
			*To++ = c;
		}
		iTo++;
	}
	*To = 0;
	return 1;
}

/*
	split functions
*/

char ** String_Split(char *String, char Separator, int *nResult)
{
	int iRead, iStart, StringLength, szArray;
	char **Array;
	
	if(!String || !Separator)
		return NULL;
	
	StringLength = strlen(String);
	iRead = 0;
	iStart = 0;
	Array = NULL;
	szArray = 0;
	while(1)
	{
		if(iRead >= StringLength)
		{
			/* assure length > 0 */
			Array = realloc(Array, (szArray + 1) * sizeof(char*));
			Array[szArray] = strdup(String + iStart);
			szArray++;
			break;
		}
		
		if(String[iRead] == Separator)
		{
			char *StringTo;
			
			Array = realloc(Array, (szArray + 1) * sizeof(char*));
			
			StringTo = malloc(iRead-iStart+1);
			memcpy(StringTo, String+iStart, iRead-iStart);
			StringTo[iRead-iStart] = 0;
			
			Array[szArray] = StringTo;
			szArray++;
			iStart = iRead+1;
		}
		iRead++;
	}
	
	/* add empty element at the end */
	Array = realloc(Array, (szArray + 1) * sizeof(char*));
	Array[szArray] = NULL;
	szArray++;
	
	if(nResult)
		*nResult = szArray - 1;
	
	return Array;
}

void String_DestroySplitArray(char **Strings)
{
	int i;
	
	if(Strings)
	{
		i = 0;
		while(Strings[i])
		{
			free(Strings[i]);
			i++;
		}
		free(Strings);
	}
}

/*
	append functions
*/

int String_AppendInit(char *Buffer, int Size, TAppendInfo *Info)
{
	if(!Buffer || !Info || !Size)
		return 0;
	
	Info->Buffer = Buffer;
	Info->Size = Size;
	Info->Pos = 0;
	
	return 1;
}

int String_AppendString(TAppendInfo *Info, char *String)
{
	char *pBuf, *pBufMax;
	
	if(!Info || !String)
		return 0;
	
	pBuf = Info->Buffer + Info->Pos;
	pBufMax = Info->Buffer + Info->Size - 1;	/* -1 for trailing '\0' */
	
	if(pBuf >= pBufMax)
		return 0;
	
	while(*String)
	{
		*pBuf++ = *String++;
		if(pBuf == pBufMax)
			break;
	}
	*pBuf = 0;
	Info->Pos = pBuf - Info->Buffer;
	
	return 1;
}

/*
	check functions
*/

int String_CheckIP(char *String)
{
	int n, i0, i1, i2, i3;
	char **Array;
	
	
	if(!String)
		return 0;
	
	Array = String_Split(String, '.', &n);
	if(!Array)
		return 0;
	
	if(n != 4)
	{
		String_DestroySplitArray(Array);
		return 0;
	}
	
	i0 = -1;
	i1 = -1;
	i2 = -1;
	i3 = -1;
	
	n = 0;
	n += 1 - String_GetNumber(Array[0], &i0, NULL);
	n += 1 - String_GetNumber(Array[1], &i1, NULL);
	n += 1 - String_GetNumber(Array[2], &i2, NULL);
	n += 1 - String_GetNumber(Array[3], &i3, NULL);
	
	String_DestroySplitArray(Array);
	
	if(n > 0)
		return 0;
	
	if(i0 < 0 || i0 >= 256
	|| i1 < 0 || i1 >= 256
	|| i2 < 0 || i2 >= 256
	|| i3 < 0 || i3 >= 256)
	{
		return 0;
	}
	
	return 1;
}

int String_IsDNSName(char *String, int lString)
{
	char *pString;
	
	if(!String)
		return -1;
	
	if(lString < 0)
		lString = strlen(String);
	
	pString = String;
	while(*pString)
	{
		if(pString - String >= lString)
			break;
		
		if(!isalnum(*pString) && *pString != '-')
			return 0;
		
		pString++;
	}
	return 1;
}

int String_IsAlphaNum(char *String, int lString)
{
	char *pString;
	
	if(!String)
		return -1;
	
	if(lString < 0)
		lString = strlen(String);
	
	pString = String;
	while(*pString)
	{
		if(pString - String >= lString)
			break;
		
		if(!isalnum(*pString))
			return 0;
		
		pString++;
	}
	return 1;
}

int String_IsAlpha(char *String, int lString)
{
	char *pString;
	
	if(!String)
		return -1;
	
	if(lString < 0)
		lString = strlen(String);
	
	pString = String;
	while(*pString)
	{
		if(pString - String >= lString)
			break;
		
		if(!isalpha(*pString))
			return 0;
		
		pString++;
	}
	return 1;
}

int String_CheckFQDN(char *String)
{
	char **Strings;
	int i, n;
	
	if(!String)
		return 0;
	
	if(strlen(String) >= 128)
		return 0;
	
	Strings = String_Split(String, '.', &n);
	if(!Strings)
		return 0;
	
	for(i=0;i<n-1;i++)
	{
		if(!Strings[i][0])
		{
			String_DestroySplitArray(Strings);
			return 0;
		}
		if(!String_IsDNSName(Strings[i], -1))
		{
			String_DestroySplitArray(Strings);
			return 0;
		}
	}
	if(!Strings[n-1][0])
	{
		String_DestroySplitArray(Strings);
		return 0;
	}
	if(!String_IsAlpha(Strings[n-1], -1))
	{
		String_DestroySplitArray(Strings);
		return 0;
	}
	if(strlen(Strings[n-1]) > 4)
	{
		String_DestroySplitArray(Strings);
		return 0;
	}
	
	String_DestroySplitArray(Strings);
	return 1;
}

int String_IsNumber(char *String)
{
	int c;
	
	if(!String)
		return 0;
	
	while(1)
	{
		c = *String;
		if(!c)
			break;
		
		if(isdigit(c))
		{
			String++;
			continue;
		}
		return 0;
	}
	return 1;
}

int String_IsEmpty(char *String)
{
	if(!String)
		return 1;
	if(!*String)
		return 1;
	return 0;
}

/* nDigits can be NULL */
int String_GetNumber(char *String, int *Number, int *nDigits)
{
	int Sign, n, c, _nDigits;
	
	if(!String || !Number)
		return 0;
	
	Sign = 1;
	if(String[0] == '-')
	{
		Sign = -1;
		String++;
	}
	
	_nDigits = 0;
	n = 0;
	while(1)
	{
		c = *String;
		if(!c)
			break;
		
		if(isdigit(c))
		{
			n = n*10 + (c - '0');
			String++;
			_nDigits++;
			continue;
		}
		if(_nDigits > 0)
			*Number = Sign*n;
		if(nDigits)
			*nDigits = _nDigits;
		return 0;
	}
	if(_nDigits <= 0)
	{
		if(nDigits)
			*nDigits = 0;
		return 0;
	}
	if(nDigits)
		*nDigits = _nDigits;
	*Number = Sign*n;
	return 1;
}


// this code is 10.5 x faster than snprintf(Buffer, szBuffer - 1, "%d", n)
char * String_IntToString(int n, char *Buffer, int szBuffer)
{
	int Remainder, Negative;
	char *pBuf, *pBufStart;
	
	
	pBufStart = Buffer;
	Negative = 0;
	if(n < 0)
	{
		if(n < -2147483647)
			return NULL;
		
		n = -n;
		Negative = 1;
		pBufStart++;
	}
	
	// check minimum buffer size (2 for positive number, 3 for negative)
	if(szBuffer < 2 + Negative)
		return NULL;
	
	pBuf = Buffer + szBuffer - 1;
	*pBuf-- = 0;
	while(1)
	{
		if(pBuf < pBufStart)
		{
			// not enough space
			return NULL;
		}
		
		Remainder = n % 10;
		n /= 10;
		
		*pBuf = '0' + Remainder;
		
		if(!n)
		{
			if(Negative)
			{
				pBuf--;
				*pBuf = '-';
				return pBuf;
			}
			else
			{
				return pBuf;
			}
		}
		
		pBuf--;
	}
	
	return NULL;
}

/*
	search/match functions
*/

#if 1

/* Boyer-Moore algorithm implementation */
char * String_BinarySearch(char *Pattern, char *String, int StringSize)
{
	int i, j, k, m, skip[256];
	
	m = strlen(Pattern);
	if(m==0)
		return String;
	
	for(k=0; k<255; k++)
		skip[k] = m;
	for(k=0; k<m-1; k++)
		skip[(unsigned int)Pattern[k]] = m-k-1;
	
	for(k=m-1; k<StringSize; k+=skip[(unsigned int)(String[k] & (255))])
	{
		for(j=m-1, i=k; j>=0 && String[i] == Pattern[j]; j--)
			i--;
		if(j == (-1))
		{
			return String+i+1;
		}
	}
	return NULL;
}

#else

/* naive binary search */
char * String_BinarySearch(char *Needle, char *String, int StringSize)
{
	char *pSearch, *pSearch2, *pNeedle;
	char *pStringEnd, *pNeedleEnd;
	int NeedleSize;
	
	NeedleSize = strlen(Needle);
	pStringEnd = String + StringSize;
	pNeedleEnd = Needle + NeedleSize;
	
	pSearch = String;
	pNeedle = Needle;
	while(1)
	{
		if(*pSearch != *pNeedle)
		{
			pSearch++;
			if(pSearch >= pStringEnd)
				return NULL;
		}
		else
		{
			pSearch2 = pSearch;
			
		_again_:
			pSearch2++;
			pNeedle++;
			
			if(pSearch2 >= pStringEnd)
				return NULL;
			
			if(pNeedle >= pNeedleEnd)
				return pSearch;
			
			if(*pSearch2 != *pNeedle)
			{
				pNeedle = Needle;
				pSearch++;
				continue;
			}
			else
			{
				goto _again_;
			}
		}
	}
	return NULL;
}

#endif


/*
	wildcard match function
	
	Florian Schintke
	
	http://user.cs.tu-berlin.de/~schintke/references/wildcards/
	
	Scans a set of characters and returns 0 if the set mismatches at this
	position in the teststring and 1 if it is matching
	Wildcard is set to the closing ] and String is unmodified if mismatched
	and otherwise the char pointer is pointing to the next character
*/
static int _WildcardFit_Set(char **Wildcard, char **String)
{
	int fit = 0;
	int negation = 0;
	int at_beginning = 1;
	
	if('!' == **Wildcard)
	{
		negation = 1;
		(*Wildcard)++;
	}
	while((']' != **Wildcard) || (1 == at_beginning))
	{
		if(0 == fit)
		{
			if(('-' == **Wildcard)
			&& ((*(*Wildcard - 1)) < (*(*Wildcard + 1)))
			&& (']' != *(*Wildcard + 1))
			&& (0 == at_beginning))
			{
				if(((**String) >= (*(*Wildcard - 1))) && ((**String) <= (*(*Wildcard + 1))))
				{
					fit = 1;
					(*Wildcard)++;
				}
			}
			else if((**Wildcard) == (**String))
			{
				fit = 1;
			}
		}
		(*Wildcard)++;
		at_beginning = 0;
	}
	if(1 == negation)
		/* change from zero to one and vice versa */
		fit = 1 - fit;
	if(1 == fit)
		(*String)++;
	
	return fit;
}


/* scans an asterisk */
static int _WildcardFit_Asterisk(char **Wildcard, char **String)
{
	/* Warning: uses multiple returns */
	int fit = 1;
	
	/* erase the leading asterisk */
	(*Wildcard)++; 
	while(('\000' != (**String)) && (('?' == **Wildcard) || ('*' == **Wildcard)))
	{
		if ('?' == **Wildcard) 
			(*String)++;
		(*Wildcard)++;
	}
	/* Now it could be that String is empty and Wildcard contains */
	/* aterisks. Then we delete them to get a proper state */
	while('*' == (**Wildcard))
		(*Wildcard)++;
	
	if(('\0' == (**String)) && ('\0' != (**Wildcard)))
		return 0;
	//	return (fit = 0);
	if(('\0' == (**String)) && ('\0' == (**Wildcard)))
		return 1;
	//	return (fit = 1); 
	else
	{
		/* Neither String nor Wildcard are empty!          */
		/* the first character of Wildcard isn't in [*?] */
		if(0 == String_Match(*Wildcard, (*String)))
		{
			do 
			{
				(*String)++;
				/* skip as much characters as possible in the teststring */
				/* stop if a character match occurs */
				while(((**Wildcard) != (**String))  && ('['  != (**Wildcard)) && ('\0' != (**String)))
					(*String)++;
			}while((('\0' != **String)) ? (0 == String_Match(*Wildcard, (*String))) : (0 != (fit = 0)));
		}
		if(('\0' == **String) && ('\0' == **Wildcard))
			fit = 1;
		return fit;
	}
}


int String_Match(char *Wildcard, char *String)
{
	int fit = 1;
	
	if(!Wildcard || !String)
		return 0;
	
	for(; ('\000' != *Wildcard) && (1 == fit) && ('\000' != *String); Wildcard++)
    {
		switch(*Wildcard)
		{
			case '[':
				Wildcard++;	/* leave out the opening square bracket */
				fit = _WildcardFit_Set(&Wildcard, &String);
				/* we don't need to decrement the wildcard as in case */
				/* of asterisk because the closing ] is still there */
				break;
			
			case '?':
				String++;
				break;
			
			case '*':
				fit = _WildcardFit_Asterisk(&Wildcard, &String);
				/* the asterisk was skipped by asterisk() but the loop will */
				/* increment by itself. So we have to decrement */
				Wildcard--;
				break;
			default:
				fit = (int) (*Wildcard == *String);
				String++;
		}
	}
	while((*Wildcard == '*') && (1 == fit)) 
		/* here the teststring is empty otherwise you cannot */
		/* leave the previous loop */ 
		Wildcard++;
	
	return (int)((1 == fit) && ('\0' == *String) && ('\0' == *Wildcard));
}


int String_IndexOf(char *String, char Character)
{
	char *pString;
	
	if(!String)
		return -1;
	
	pString = String;
	while(*pString)
	{
		if(*pString == Character)
			return (int)(pString - String);
		pString++;
	}
	return -1;
}


int String_LastIndexOf(char *String, char Character)
{
	char *pString;
	int lString;
	
	if(!String)
		return -1;
	
	lString = strlen(String);
	pString = String + lString - 1;
	while(pString >= String)
	{
		if(*pString == Character)
			return (int)(pString - String);
		pString--;
	}
	return -1;
}


int String_Trim(char *Line, int MaxLength)
{
	int iStart, iEnd;
	char c;
	
	if(!Line)
		return 0;
	
	if(MaxLength == 0)
		MaxLength = strlen(Line);
	
	for(iStart=0;iStart<MaxLength;iStart++)
	{
		c = Line[iStart];
		if(c!=' ' && c!='\t')
			break;
	}
	
	for(iEnd=iStart+1;iEnd<MaxLength;iEnd++)
	{
		c = Line[iEnd];
		if(c==0)
			break;
	}
	iEnd--;
	while(iEnd >= iStart)
	{
		c = Line[iEnd];
		if(c!=0 && c!=' ' && c!='\t' && c!=10 && c!=13)
			break;
		iEnd--;
	}
	iEnd++;
	
	memmove(Line, Line+iStart, iEnd-iStart);
	Line[iEnd-iStart] = 0;
	
	return iEnd-iStart;
}


/*
	"toto", "tot"	->	1
	"toto", "to"	->	1
	"toto", "ta"	->	0
	"tot", "toto"	->	0
*/
int String_StartsWith(char *String, char *Needle)
{
	int Skew;
	
	while(1)
	{
		if(!*Needle)
			return 1;
		
		Skew = (int)(*String - *Needle);
		if(Skew)
			return 0;
		
		String++;
		Needle++;
	}
}

int String_StartsWithEx(char *String, char *Needle, char **pTrail)
{
	int Skew;
	
	while(1)
	{
		if(!*Needle)
		{
			*pTrail = String;
			return 1;
		}
		
		Skew = (int)(*String - *Needle);
		if(Skew)
			return 0;
		
		String++;
		Needle++;
	}
}

int String_EndsWith(char *String, char *Needle)
{
	int lString = strlen(String);
	int lNeedle = strlen(Needle);
	
	if(lNeedle > lString)
		return 0;
	
	return (memcmp(String + lString - lNeedle, Needle, lNeedle) == 0);
}

// strndup is only define in gnu string.h, not in win32
char * String_Duplicate(char *String, int lString)
{
	char *NewString;
	
	if(!String)
		return NULL;
	
	if(!lString)
		return strdup(String);
	
	NewString = malloc(lString + 1);
	memcpy(NewString, String, lString);
	NewString[lString] = 0;
	
	return NewString;
}


#if 0
/*
	toto/plop -> plop
*/
int String_GetBasename(char *Basename, int szBasename, const char *Path)
{
	const char *cp;
	int Length;
	int n;
	
	
	/* argument consistency check */
	if(!Path)
		return 0;
	
	/* skip leading slashes */
	Length = strspn(Path, "/");
	if(Length > 0)
		Path += Length - 1;
	if(Path[0] == '/' && Path[1] == '\0')
	{
		strncpy(Basename, "/", szBasename);
		return 1;
	}
	
	/* skip trailing slashes. */
	Length = strlen(Path) - 1;
	for(; Length > 0 && Path[Length] == '/'; Length--)
		;
	cp = Path + Length;
	
	/* look for the beginning of the final path component */
	for(; *cp != '/' && cp > Path; cp--)
		;
	
	/* copy basename to result buffer */
	if(cp != Path)
		cp++; /* the path consisted of more than one component */
	n = Length - (cp - Path) + 1;
	if(n > MAX_PATH)
		n = MAX_PATH;
	if(n >= szBasename)
		return 0;
	
	memmove(Basename, cp, n);
	Basename[n] = '\0';
	
	return 1;
}

/*
	plop -> 
	toto/plop -> toto
	toto/plop/ -> toto/plop
*/
int String_GetPathname(char *Pathname, int szPathname, const char *Filename)
{
	int i, iLastSlash;
	
	iLastSlash = 0;
	i = 0;
	while(1)
	{
		if(!Filename[i])
		{
			if(iLastSlash >= 0)
				Pathname[iLastSlash] = 0;
			return 1;
		}
		if(Filename[i] == '/')
			iLastSlash = i;
		if(i >= szPathname)
			return 0;
		Pathname[i] = Filename[i];
		i++;
	}
}


/*
	./plop	->	{cwd}/plop/
	./.		->	{cwd}/
	./..	->	{cwd-1}/
	/plop/plop/./../	-> /plop/
	
	Result must be at least 2 characters length "/\0"
*/
int String_GetAbsolutePath(char *AbsPath, int szAbsPath, char *Path)
{
	char LongAbsPath[MAX_PATH], *Tokens[MAX_DEPTH];
	int i, j, k, Length;
	
	if(Path[0] == '/')
	{
		/* copy string */
		
		i = 0;
		while(1)
		{
			LongAbsPath[i] = Path[i];
			if(!Path[i])
				break;
			if(i >= MAX_PATH)
			{
				//printf("overflow\n");
				return 0;
			}
			i++;
		}
		Length = i;
	}
	else
	{
		/* copy cwd then concatenate string */
		
		LongAbsPath[0] = 0;
		getcwd(LongAbsPath, sizeof(LongAbsPath));
		j = 0;
		while(1)
		{
			if(!LongAbsPath[j])
			{
				LongAbsPath[j] = '/';
				j++;
				break;
			}
			if(j >= MAX_PATH-1)
			{
				//printf("overflow\n");
				return 0;
			}
			j++;
		}
		
		i = 0;
		while(1)
		{
			LongAbsPath[i+j] = Path[i];
			if(!Path[i])
				break;
			if(i+j >= MAX_PATH)
			{
				//printf("overflow\n");
				return 0;
			}
			i++;
		}
		Length = i+j;
	}
	
	/* build tree */
	j = 0;
	memset(Tokens, 0, MAX_DEPTH * sizeof(char*));
	for(i=0;i<Length;i++)
	{
		if(LongAbsPath[i] != '/' && !Tokens[j])
		{
			Tokens[j] = &LongAbsPath[i];
			continue;
		}
		if(LongAbsPath[i] == '/' && Tokens[j])
		{
			LongAbsPath[i] = 0;
			j++;
			continue;
		}
	}
	
	/* simplify tree */
	i = 0;
	while(Tokens[i])
	{
		/* skip '.' entry */
		if(strcmp(Tokens[i], ".") == 0)
		{
			j = i;
			while(Tokens[j+1])
			{
				Tokens[j] = Tokens[j+1];
				j++;
			}
			Tokens[j] = NULL;
			
			continue;
		}
		
		if(strcmp(Tokens[i], "..") == 0)
		{
			if(i == 0)
			{
				/* .. conducts to /, just shift all >1 to 0 offset */
				j = i;
				while(Tokens[j+1])
				{
					Tokens[j] = Tokens[j+1];
					j++;
				}
				Tokens[j] = NULL;
			}
			else
			{
				/* shift all >i to i-1 offset */
				i--;
				j = i;
				while(Tokens[j+2])
				{
					Tokens[j] = Tokens[j+2];
					j++;
				}
				Tokens[j] = NULL;
			}
			
			continue;
		}
		
		i++;
	}
	
	/* build string from simplified tree */
	i = 0;
	k = 1;
	AbsPath[0] = '/';
	while(Tokens[i])
	{
		j = 0;
		while(Tokens[i][j])
		{
			AbsPath[k] = Tokens[i][j];
			k++;
			j++;
			
			if(k >= szAbsPath)
				return 0;
		}
		AbsPath[k] = '/';
		k++;
		
		if(k >= szAbsPath)
			return 0;
		i++;
	}
	AbsPath[k] = 0;
	
	return 1;
}

/* identical to String_GetAbsolutePath, but assume that a file is requested */
int String_GetAbsoluteFile(char *AbsPath, int szAbsPath, char *Path)
{
	if(String_GetAbsolutePath(AbsPath, szAbsPath, Path))
	{
		int Length;
		
		// replace tailing '/' by '\0'
		Length = strlen(AbsPath);
		if(Length >= 2)
		{
			AbsPath[Length-1] = 0;
			return 1;
		}
	}
	return 0;
}
#endif


int String_IsBinary(char *String, int lString)
{
	int i;
	BYTE c;
	
	for(i=0;i<lString;i++)
	{
		c = (BYTE)String[i];
		if((c < 32 && c != '\r' && c != '\n' && c != '\t') || (c > 126))
			return 1;
	}
	return 0;
}


static unsigned char ToHexArray[] = "0123456789abcdef";

void String_PrintBinary(FILE *File, unsigned char *String, int lString, int SymbolPerLine)
{
	unsigned char *Line, *pLine, *pBuf, *pBufEnd;
	int lString_div, lString_mod, lLine;
	int i, b0, b1;
	
	
	lLine = SymbolPerLine * 3;
	Line = malloc(lLine);
	
	lString_div = lString / SymbolPerLine;
	lString_mod = lString % SymbolPerLine;
	
	for(i=0;i<lString_div;i++)
	{
		pLine = Line;
		pBuf = String + i * SymbolPerLine;
		pBufEnd = String + i * SymbolPerLine + SymbolPerLine;
		while(pBuf < pBufEnd)
		{
			b0 = (*pBuf) & 0x0f;
			b1 = (*pBuf / 16) & 0x0f;
			
			*pLine++ = ToHexArray[b1];
			*pLine++ = ToHexArray[b0];
			*pLine++ = ' ';
			
			pBuf++;
		}
		fwrite(Line, 1, lLine, File);
		fwrite("\n", 1, 1, File);
	}
	
	pLine = Line;
	pBuf = String + i * SymbolPerLine;
	pBufEnd = String + i * SymbolPerLine + lString_mod;
	while(pBuf < pBufEnd)
	{
		b0 = (*pBuf) & 0x0f;
		b1 = (*pBuf / 16) & 0x0f;
		
		*pLine++ = ToHexArray[b1];
		*pLine++ = ToHexArray[b0];
		*pLine++ = ' ';
			
		pBuf++;
	}
	fwrite(Line, 1, lString_mod * 3, File);
	fwrite("\n", 1, 1, File);
	
	free(Line);
}
