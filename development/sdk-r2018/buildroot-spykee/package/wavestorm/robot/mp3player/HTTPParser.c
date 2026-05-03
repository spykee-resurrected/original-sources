#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Types.h>
#include <Strings.h>
#include <HTTPParser.h>

#if 0

void HTTPParser_DumpParser(THTTPParser *Parser)
{
	printf("*** dump parser ***\n");
	if(!Parser)
	{
		printf("<empty>\n");
	}
	else
	{
		THTTPMsg *pMsg;
		int i, j;
		
		
		printf("Buffer: [%.*s]\n", Parser->lBuffer, Parser->Buffer);
		printf("lBuffer:    %d\n", Parser->lBuffer);
		printf("szBuffer:   %d\n", Parser->szBuffer);
		printf("lProcessed: %d\n", Parser->lProcessed);
		printf("lMsg:       %d\n", Parser->lMsg);
		
		for(i=0;i<Parser->lMsg;i++)
		{
			pMsg = &Parser->Msg[i];
			
			printf("Msg(%d):\n", i);
			printf("  Status:   %d\n", pMsg->Status);
			printf("  lHeaders: %d\n", pMsg->lHeaders);
			
			for(j=0;j<pMsg->lHeaders;j++)
				printf("    [%s]\n", pMsg->Headers[j]);
			
			printf("  lBody:    %d\n", pMsg->lBody);
			if(pMsg->Body)
				printf("  Body: [%.*s]\n", pMsg->lBody, pMsg->Body);
		}
	}
	printf("*** dump parser ***\n");
}


void HTTPParser_DumpMsg(THTTPMsg *Msg)
{
	printf("*** dump msg ***\n");
	if(!Msg)
	{
		printf("<empty>\n");
	}
	else
	{
		int j;
		
		printf("  Status:   %d\n", Msg->Status);
		printf("  lBody:    %d\n", Msg->lBody);
		printf("  lHeaders: %d\n", Msg->lHeaders);
		
		for(j=0;j<Msg->lHeaders;j++)
			printf("    [%s]\n", Msg->Headers[j]);
		
		//printf("  lBody: %d\n", pMsg->lBody);
		if(Msg->Body)
			printf("  Body: [%.*s]\n", Msg->lBody, Msg->Body);
	}
	printf("*** dump msg ***\n");
}

#endif


THTTPParser *HTTPParser_Open(int szBuffer)
{
	THTTPParser *Parser;
	
	Parser = malloc(sizeof(THTTPParser));
	memset(Parser, 0, sizeof(THTTPParser));
	
	Parser->Buffer = realloc(NULL, szBuffer);
	Parser->szBuffer = szBuffer;
	
	// initialize first message
	Parser->Msg = realloc(NULL, sizeof(THTTPMsg));
	memset(Parser->Msg, 0, sizeof(THTTPMsg));
	Parser->Msg[0].Status = STATUS_READ_HEADERS;
	Parser->lMsg = 1;
	
	return Parser;
}


void HTTPParser_Close(THTTPParser *Parser)
{
	if(Parser)
	{
		if(Parser->Buffer)
			free(Parser->Buffer);
		
		if(Parser->Msg)
		{
			THTTPMsg *pMsg;
			int i, j;
			
			for(i=0;i<Parser->lMsg;i++)
			{
				pMsg = &Parser->Msg[i];
				
				if(pMsg->Headers)
				{
					for(j=0;j<pMsg->lHeaders;j++)
					{
						if(pMsg->Headers[j])
							free(pMsg->Headers[j]);
					}
					
					free(pMsg->Headers);
				}
				
				if(pMsg->Body)
					free(pMsg->Body);
			}
			
			free(Parser->Msg);
		}
		
		free(Parser);
	}
}


int HTTPParser_Parse(THTTPParser *Parser, char *Buffer, int szBuffer)
{
	THTTPMsg *pMsg;
	
	
	//printf("HTTPParser_Parse(): [%.*s]\n", szBuffer, Buffer);
	
	// current message
	pMsg = &Parser->Msg[Parser->lMsg - 1];
	
	// append data to buffer
	while(szBuffer + Parser->lBuffer > Parser->szBuffer)
	{
		Parser->szBuffer *= 2;
		Parser->Buffer = realloc(Parser->Buffer, Parser->szBuffer);
	}
	
	memcpy(Parser->Buffer + Parser->lBuffer, Buffer, szBuffer);
	Parser->lBuffer += szBuffer;
	
	
	// parse header
	if(pMsg->Status == STATUS_READ_HEADERS)
	{
		char *pHeader, *pHeaderStart, *pHeaderMax;
		
		
		pHeader = Parser->Buffer + Parser->lProcessed;
		pHeaderStart = pHeader;
		pHeaderMax = Parser->Buffer + Parser->lBuffer;
		
		
		while(1)
		{
			if(*pHeader == '\012')
			{
				// we found another header
				char *Header;
				int lHeader;
				
				
				lHeader = (int)(pHeader - pHeaderStart) - 1;
				
				//printf("lHeader: %d\n", lHeader);
				if(lHeader > 0)
				{
					Header = String_Duplicate(pHeaderStart, lHeader);
					
					pMsg->Headers = realloc(pMsg->Headers, (pMsg->lHeaders + 1) * sizeof(char*));
					pMsg->Headers[pMsg->lHeaders] = Header;
					pMsg->lHeaders++;
					
					//printf("new header: [%s]\n", Header);
					
					pHeader++;
					pHeaderStart = pHeader;
					Parser->lProcessed = (int)(pHeader - Parser->Buffer);
					
					if(strncasecmp(Header, "content-length: ", 16) == 0)
					{
						pMsg->lBody = atoi(Header + 16);
					}
				}
				else
				{
					//printf("found empty header, last of the message\n");
					if(pMsg->lBody)
					{
						//printf("content-length = %d, read body\n", pMsg->lBody);
						pMsg->Status = STATUS_READ_BODY;
						Parser->lProcessed = (int)(pHeader - Parser->Buffer) + 1;
						//printf("lProcessed = %d\n", Parser->lProcessed);
						break;
					}
					else
					{
						Parser->lProcessed = (int)(pHeader - Parser->Buffer) + 1;
						pMsg->Status = STATUS_DONE;
						
						// new message
						Parser->Msg = realloc(Parser->Msg, (Parser->lMsg + 1) * sizeof(THTTPMsg));
						memset(&Parser->Msg[Parser->lMsg], 0, sizeof(THTTPMsg));
						Parser->Msg[Parser->lMsg].Status = STATUS_READ_HEADERS;
						Parser->lMsg++;
					}
					pHeader++;
				}
			}
			else
			{
				pHeader++;
			}
			
			if(pHeader >= pHeaderMax)
			{
				//printf("break cause: eos\n");
				//printf("lProcessed = %d\n", Parser->lProcessed);
				
				// flush data
				memmove(Parser->Buffer, Parser->Buffer + Parser->lProcessed, Parser->lBuffer - Parser->lProcessed);
				Parser->lBuffer -= Parser->lProcessed;
				Parser->lProcessed = 0;
				
				return 1;
			}
		}
	}
	
	if(pMsg->Status == STATUS_READ_BODY)
	{
		//printf("do something with data\n");
		if(Parser->lBuffer - Parser->lProcessed >= pMsg->lBody)
		{
			int Offset;
			
			pMsg->Body = String_Duplicate(Parser->Buffer + Parser->lProcessed, pMsg->lBody);
			pMsg->Status = STATUS_DONE;
			
			// flush data
			Offset = Parser->lProcessed + pMsg->lBody;
			memmove(Parser->Buffer, Parser->Buffer + Offset, Parser->lBuffer - Offset);
			Parser->lBuffer -= Offset;
			Parser->lProcessed = 0;
			
			// new message
			Parser->Msg = realloc(Parser->Msg, (Parser->lMsg + 1) * sizeof(THTTPMsg));
			memset(&Parser->Msg[Parser->lMsg], 0, sizeof(THTTPMsg));
			Parser->Msg[Parser->lMsg].Status = STATUS_READ_HEADERS;
			Parser->lMsg++;
		}
	}
	
	return 1;
}


THTTPMsg * HTTPParser_GetMsg(THTTPParser *Parser)
{
	THTTPMsg *Msg;
	
	
	// invalid argument
	if(!Parser)
		return NULL;
	
	// no message
	if(Parser->lMsg <= 0)
		return NULL;
	
	// no full message
	if(Parser->Msg[0].Status != STATUS_DONE)
		return NULL;
	
	// copy data
	Msg = malloc(sizeof(THTTPMsg));
	memcpy(Msg, &Parser->Msg[0], sizeof(THTTPMsg));
	
	// shift down messages
	Parser->lMsg--;
	if(Parser->lMsg > 0)
		memmove(&Parser->Msg[0], &Parser->Msg[1], Parser->lMsg * sizeof(THTTPMsg));
	
	return Msg;
}


void HTTPParser_DestroyMsg(THTTPMsg *Msg)
{
	if(Msg)
	{
		int i;
		
		if(Msg->Headers)
		{
			for(i=0;i<Msg->lHeaders;i++)
			{
				if(Msg->Headers[i])
					free(Msg->Headers[i]);
			}
			free(Msg->Headers);
		}
		
		if(Msg->Body)
			free(Msg->Body);
		
		free(Msg);
	}
}


#if 0

// sample application

int Append(THTTPParser *Parser, char *String)
{
	return HTTPParser_Parse(Parser, String, strlen(String));
}

int main(int nArgs, char **Args)
{
	THTTPParser *Parser;
	THTTPMsg *Msg;
	char Buffer[1024];
	int szRead;
	
	
	
_again_all_:
	
	Parser = HTTPParser_Open(64);
	if(!Parser)
	{
		printf("error: HTTPParser_Open()\n");
		return 0;
	}
	
	
_again_msg_:
	
	Append(Parser, "RTSP/1.0 200 OK\r\n");
	Append(Parser, "Server: DSS/3.0.1 [v338]-Linux\r\n");
	Append(Parser, "Cseq: 1\r\n");
	Append(Parser, "Last-Modified: Wed, 26 Sep 2001 15:38:33 GMT Cache-Control: must-revalidate\r\n");
	Append(Parser, "Content-length: 42\r\n");
	Append(Parser, "Date: Tue, 06 Aug 2002 17:40:53 GMT\r\n");
	Append(Parser, "Expires: Tue, 06 Aug 2002 17:40:53 GMT\r\n");
	Append(Parser, "Content-Type: application/sdp\r\n");
	Append(Parser, "x-Accept-Retransmit: our-retransmit\r\n");
	Append(Parser, "Content-Base: rtsp://darwin.horizonlive.com:554/finlayson/sample-h263-ulaw-8000.mov/\r\n");
	Append(Parser, "\r\n");
	
	Append(Parser, "v=0\n");
	Append(Parser, "s=/finlayson/sample-h263-ulaw-8000.mov");
	
	
	Append(Parser, "DESCRIBE rtsp://10.10.2.32:554/Test RTSP/1.0\r\n");
	Append(Parser, "CSeq: 1\r\n");
	
	
	while(1)
	{
		Msg = HTTPParser_GetMsg(Parser);
		if(!Msg)
			break;
		
		//HTTPParser_DumpMsg(Msg);
		
		HTTPParser_DestroyMsg(Msg);
	}
	
	
	Append(Parser, "Accept: application/sdp\r\n");
	Append(Parser, "User-Agent: QTS/1.0\r\n");
	Append(Parser, "\r\n");
	
	Append(Parser, "DESCRIBE rtsp://10.10.2.32:554/Test RTSP/1.0");
	Append(Parser, "\r");
	Append(Parser, "\n");
	Append(Parser, "CSeq: 1\r\n");
	Append(Parser, "Accept: application/sdp\r\n");
	Append(Parser, "User-Agent: QTS/1.0");
	Append(Parser, "\r");
	Append(Parser, "\n");
	Append(Parser, "\r");
	Append(Parser, "\n");
	
	
	while(1)
	{
		Msg = HTTPParser_GetMsg(Parser);
		if(!Msg)
			break;
		
		//HTTPParser_DumpMsg(Msg);
		
		HTTPParser_DestroyMsg(Msg);
	}
	
	//goto _again_msg_;
	
	//Append(Parser, "\r\n");
	
	
	//HTTPParser_DumpParser(Parser);
	
	HTTPParser_Close(Parser);
	
	//goto _again_all_;
	
	return 0;
}


#endif
