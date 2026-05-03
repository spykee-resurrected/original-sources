#ifndef _INC_HTTP_PARSER_H_
#define _INC_HTTP_PARSER_H_

#define STATUS_READ_HEADERS		0
#define STATUS_READ_BODY		1
#define STATUS_DONE				2

typedef struct
{
	char **Headers;
	int lHeaders;
	
	char *Body;
	int lBody;	//	= Content-Length
	
	int Status;
	
}THTTPMsg;


typedef struct
{
	char *Buffer;
	int szBuffer;
	int lBuffer;
	int lProcessed;
	
	THTTPMsg *Msg;
	int lMsg;
	
}THTTPParser;


THTTPParser *	HTTPParser_Open(int szBuffer);
void			HTTPParser_Close(THTTPParser *Parser);

int				HTTPParser_Parse(THTTPParser *Parser, char *Buffer, int szBuffer);

THTTPMsg *		HTTPParser_GetMsg(THTTPParser *Parser);
void			HTTPParser_DestroyMsg(THTTPMsg *Msg);



#endif
