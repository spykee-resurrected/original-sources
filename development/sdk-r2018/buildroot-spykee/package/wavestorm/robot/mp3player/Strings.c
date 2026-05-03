#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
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
	uint8 c;
	int i;
	
	for(i=0;i<256;i++)
		Base64_rTable[i] = -1;
	
	for(i=0;i<64;i++)
	{
		c = (uint8)Base64_Table[i];
		Base64_rTable[c] = i;
	}
}


int String_Base64EncodeSize(int Size)
{
	return ((Size + 2) / 3) * 4;
}


int String_Base64EncodeInputSize(int OutSize)
{
	return (OutSize / 4) * 3;
}


int String_Base64Encode(uint8 *String, int lString, uint8 **pBufferOut, int *pszBufferOut)
{
	const uint8 *StrIn = String;
	uint8 *pBuf, *BufferOut;
	
	
	if(lString <= 0 || ((lString + 2) / 3) >= (1 << (sizeof(int) * 8 - 2)))
		return 0;
	
	if(!pBufferOut || !pszBufferOut)
		return 0;
	
	if(!*pBufferOut)
	{
		BufferOut = (uint8*)malloc(((lString + 2) / 3) * 4);
		*pBufferOut = BufferOut;
	}
	else
	{
		BufferOut = *pBufferOut;
	}
	
	pBuf = BufferOut;
	while(lString > 2)
	{
		/* keep going until we have less than 24 bits */
		*pBuf++ = Base64_Table[StrIn[0] >> 2];
		*pBuf++ = Base64_Table[((StrIn[0] & 0x03) << 4) + (StrIn[1] >> 4)];
		*pBuf++ = Base64_Table[((StrIn[1] & 0x0f) << 2) + (StrIn[2] >> 6)];
		*pBuf++ = Base64_Table[StrIn[2] & 0x3f];

		StrIn += 3;
		lString -= 3; /* we just handle 3 octets of data */
	}
	
	/* now deal with the tail end of things */
	if(lString != 0)
	{
		*pBuf++ = Base64_Table[StrIn[0] >> 2];
		if(lString > 1)
		{
			*pBuf++ = Base64_Table[((StrIn[0] & 0x03) << 4) + (StrIn[1] >> 4)];
			*pBuf++ = Base64_Table[(StrIn[1] & 0x0f) << 2];
			*pBuf++ = Base64_Pad;
		}
		else
		{
			*pBuf++ = Base64_Table[(StrIn[0] & 0x03) << 4];
			*pBuf++ = Base64_Pad;
			*pBuf++ = Base64_Pad;
		}
	}
	
	*pszBufferOut = (int)(pBuf - BufferOut);
	
	return 1;
}

/* as above, but backwards. :) */
int String_Base64Decode(uint8 *String, int lString, uint8 **pBufferOut, int *pszBufferOut)
{
	const uint8 *StrIn = String;
	int ch, i = 0, j = 0, k;
	uint8 *BufferOut;
	
	
	if(!Base64InitOK)
	{
		String_Base64Init();
		Base64InitOK = 1;
	}
	
	if(!pBufferOut || !pszBufferOut)
		return 0;
	
	if(!*pBufferOut)
	{
		BufferOut = (uint8*)malloc(lString);
		*pBufferOut = BufferOut;
	}
	else
	{
		BufferOut = *pBufferOut;
	}
	
	//printf("%s:%d\n", __FILE__, __LINE__);
	
	/* run through the whole string, converting as we go */
	while((ch = *StrIn++) != '\0' && lString-- > 0)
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
				BufferOut[j] = ch << 2;
				break;
			case 1:
				BufferOut[j++] |= ch >> 4;
				BufferOut[j] = (ch & 0x0f) << 4;
				break;
			case 2:
				BufferOut[j++] |= ch >>2;
				BufferOut[j] = (ch & 0x03) << 6;
				break;
			case 3:
				BufferOut[j++] |= ch;
				break;
		}
		i++;
	}
	
	//printf("%s:%d\n", __FILE__, __LINE__);
	
	k = j;
	/* mop things up if we ended on a boundary */
	if(ch == Base64_Pad)
	{
		switch(i % 4)
		{
			case 1:
				free(BufferOut);
				return 0;
			case 2:
				k++;
			case 3:
				BufferOut[k++] = 0;
		}
	}
	
	*pszBufferOut = j;
	
	return 1;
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
			x = (int)(uint8)c;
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

void String_Append_Init(TAppendInfo *Info, int MaxSize)
{
	memset(Info, 0, sizeof(TAppendInfo));
	Info->MaxSize = MaxSize;
}


static void _String_Append_StringBlock(TAppendInfo *Info, char *String, int lString)
{
	int lCopy;
	
	
	lCopy = lString;
	if(lString + Info->lBuffer >= Info->szBuffer)
	{
		int szBuffer = ((lString + Info->lBuffer) / 2 + 1) * 2;
		if(szBuffer > Info->MaxSize)
		{
			szBuffer = Info->MaxSize;
			lCopy = szBuffer - Info->lBuffer - 1;
		}
		if(Info->szBuffer != szBuffer)
		{
			Info->szBuffer = szBuffer;
			Info->Buffer = realloc(Info->Buffer, Info->szBuffer);
		}
	}
	
	if(lCopy > 0)
	{
		memcpy(Info->Buffer + Info->lBuffer, String, lCopy);
		Info->lBuffer += lCopy;
		Info->Buffer[Info->lBuffer] = 0;
	}
}


void String_Append_String(TAppendInfo *Info, char *String)
{
	int lString;
	
	lString = strlen(String);
	_String_Append_StringBlock(Info, String, lString);
}


void String_Append_StringVar(TAppendInfo *Info, const char *Format, ...)
{
	char String[1024];
	int lString;
	va_list arg;
	
	
	va_start(arg, Format);
	lString = vsnprintf(String, sizeof(String) - 1, Format, arg);
	va_end(arg);
	
	_String_Append_StringBlock(Info, String, lString);
}


char *String_Append_Finalize(TAppendInfo *Info, int *pLength)
{
	if(pLength)
		*pLength = Info->lBuffer;
	return Info->Buffer;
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


static char _ToLowerArray[256] = {
	  0,   1,   2,   3,   4,   5,   6,   7,   8,   9,  10,  11,  12,  13,  14,  15,
	 16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,  30,  31,
	 32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,
	 48,  49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,
	 64,  97,  98,  99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
	112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122,  91,  92,  93,  94,  95,
	 96,  97,  98,  99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
	112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
	128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143,
	144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159,
	160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175,
	176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
	192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207,
	208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
	224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239,
	240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255
};

static char _ToUpperArray[256] = {
	  0,   1,   2,   3,   4,   5,   6,   7,   8,   9,  10,  11,  12,  13,  14,  15,
	 16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,  30,  31,
	 32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,
	 48,  49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,
	 64,  65,  66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,  78,  79,
	 80,  81,  82,  83,  84,  85,  86,  87,  88,  89,  90,  91,  92,  93,  94,  95,
	 96,  65,  66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,  78,  79,
	 80,  81,  82,  83,  84,  85,  86,  87,  88,  89,  90, 123, 124, 125, 126, 127,
	128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143,
	144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159,
	160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175,
	176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
	192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207,
	208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
	224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239,
	240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255
};


void String_ToLower(char *String)
{
	uint32 c;
	
	while(1)
	{
		c = *String;
		if(!c)
			break;
		
		*String++ = _ToLowerArray[c];
	}
}


void String_ToUpper(char *String)
{
	uint32 c;
	
	while(1)
	{
		c = *String;
		if(!c)
			break;
		
		*String++ = _ToUpperArray[c];
	}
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
	
	if(lString < 0)
		return strdup(String);
	
	NewString = malloc(lString + 1);
	memcpy(NewString, String, lString);
	NewString[lString] = 0;
	
	return NewString;
}


int String_IsBinary(char *String, int lString)
{
	int i;
	uint8 c;
	
	for(i=0;i<lString;i++)
	{
		c = (uint8)String[i];
		if((c < 32 && c != '\r' && c != '\n' && c != '\t') || (c > 126))
			return 1;
	}
	return 0;
}


static unsigned char ToHexArray[] = "0123456789abcdef";

int String_Escape(uint8 *In, int lIn, char *Out, int lOut, int Options)
{
	uint8 *pInEnd, *pIn, *pOut, Byte;
	
	
	if(!In || lIn < 0 || !Out || lOut <= 0)
		return 0;
	
	if(!(Options & ESCAPE_OPT_ALL) && (Options & ESCAPE_OPT_NOESCAPECHAR))
		return 0;
	
	if(!(Options & ESCAPE_OPT_NOESCAPECHAR))
	{
		if(lOut < 3 * lIn + 1)
			return 0;
	}
	else
	{
		if(lOut < 2 * lIn + 1)
			return 0;
	}
	
	pIn = In;
	pInEnd = In + lIn;
	pOut = (uint8*)Out;
	
	if(!(Options & ESCAPE_OPT_ALL))
	{
		while(pIn < pInEnd)
		{
			Byte = *pIn++;
			if(Byte >= 20 && Byte <= 126 && Byte != '\\')	// we must escape '\\'
			{
				*pOut++ = (char)Byte;
			}
			else
			{
				*pOut++ = '\\';
				*pOut++ = ToHexArray[Byte / 16];
				*pOut++ = ToHexArray[Byte % 16];
			}
		}
	}
	else
	{
		if(!(Options & ESCAPE_OPT_NOESCAPECHAR))
		{
			while(pIn < pInEnd)
			{
				Byte = *pIn++;
				*pOut++ = '\\';
				*pOut++ = ToHexArray[Byte / 16];
				*pOut++ = ToHexArray[Byte % 16];
			}
		}
		else
		{
			while(pIn < pInEnd)
			{
				Byte = *pIn++;
				*pOut++ = ToHexArray[Byte / 16];
				*pOut++ = ToHexArray[Byte % 16];
			}
		}
	}
	*pOut = 0;
	
	return 1;
}
