#ifndef _INC_STRINGS_H_
#define _INC_STRINGS_H_

#include <Types.h>

#include <stdarg.h>

/* Macros */
#define String_SafeRelplace(sout,sin)	\
do						\
{						\
	if(sout)			\
		free(sout);		\
	sout = NULL;		\
	if(sin)				\
		sout = strdup(sin);	\
}while(0)

#define String_SafeFree(s)	\
do				\
{				\
	if(s)		\
		free(s);\
	s = NULL;	\
}while(0)

#define String_IsEmpty(s)	((!s)?1:((!*s)?1:0))


/* base 64 */
int		String_Base64EncodeSize(int Size);
int		String_Base64EncodeInputSize(int OutSize);
int		String_Base64Encode(uint8 *String, int lString, uint8 **pBufferOut, int *pszBufferOut);
int		String_Base64Decode(uint8 *String, int lString, uint8 **pBufferOut, int *pszBufferOut);

/* url */
int		String_URLEncode(char *From, char *To, int Length);
int		String_URLDecode(char *From, char *To, int Length);

/* split */
char **	String_Split(char *String, char Separator, int *nResult);
void 	String_DestroySplitArray(char **Strings);

/* append */
typedef struct
{
	int		MaxSize;
	char *	Buffer;
	int		szBuffer;
	int		lBuffer;
	
}TAppendInfo;

void	String_Append_Init(TAppendInfo *Info, int MaxSize);
void	String_Append_String(TAppendInfo *Info, char *String);
void	String_Append_StringVar(TAppendInfo *Info, const char *Format, ...);
char *	String_Append_Finalize(TAppendInfo *Info, int *pLength);


/* check */
// set lString to -1 to test the whole string
int		String_IsDNSName(char *String, int lString);
int		String_IsAlphaNum(char *String, int lString);
int		String_IsAlpha(char *String, int lString);

int		String_CheckIP(char *String);
int		String_CheckFQDN(char *String);

int		String_IsNumber(char *String);
int		String_GetNumber(char *String, int *Number, int *nDigits);
char *	String_IntToString(int n, char *Buffer, int szBuffer);

/* search */
char *	String_BinarySearch(char *Pattern, char *String, int StringSize);
int		String_Match(char *Wildcard, char *String);
int		String_IndexOf(char *String, char Character);
int		String_LastIndexOf(char *String, char Character);

/* clean */
/* MaxLength = 0 : automatic trim */
int		String_Trim(char *Line, int MaxLength);

/* conversion */
void	String_ToLower(char *String);
void	String_ToUpper(char *String);

/* comparison */
int		String_StartsWith(char *String, char *Needle);
int		String_StartsWithEx(char *String, char *Needle, char **pTrail);
int		String_EndsWith(char *String, char *Needle);

/* copy */
// if lString=0, full duplicate, else truncated duplicate
char *	String_Duplicate(char *String, int lString);

/* format */
// lString is required
int		String_IsBinary(char *String, int lString);

#define ESCAPE_OPT_NONE			0
#define ESCAPE_OPT_ALL			1
#define ESCAPE_OPT_NOESCAPECHAR	2	// valid only with ESCAPE_OPT_ALL
int		String_Escape(uint8 *In, int lIn, char *Out, int lOut, int Options);

#endif
