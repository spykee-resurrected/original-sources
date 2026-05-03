#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#include <CliParser.h>
#include <HTTPParser.h>
#include <Log.h>
#include <MP3.h>
#include <NetHelpers.h>
#include <Strings.h>
#include <TimeTools.h>
#include <FileSystem.h>
#include <SoundEngine.h>
#include <Threads.h>


#define SOUND_SAMPLE_RATE               16000
#define HTTP_BUFFER_SIZE				512*1024

int IsPlaying = 0;
void *StreamHandle = NULL;
FILE *File = NULL;
int Socket = -1;
uint8 *NetBuffer = NULL;				// this is a circular buffer
int szNetBuffer = 0;
int lNetBuffer = 0;
int iwNetBuffer = 0;
CRITICAL_SECTION NetCS;


static int WriteCallback(int *Buffer, int nsBuffer, void *Parameter)
{
	int Result;
	
	LOG_DEBUG("WriteCallback(%d)\n", nsBuffer);
	
_retry_:
	Result = SoundEngine_Stream_Write(StreamHandle, Buffer, nsBuffer, 0);
	if(!Result)
	{
		// retry later
		LOG_DEBUG("wait\n");
		Time_Sleep(100);
		goto _retry_;
	}
	
	return 1;
}


static void CloseCallback(void *Parameter)
{
	IsPlaying = 0;
}


static int ReadCallback(uint8 *Buffer, int szBuffer, void *Parameter)
{
	if(!File)
		return -1;
	
	return fread(Buffer, 1, szBuffer, File);
}


static int EOSCallback(void *Parameter)
{
	if(!File)
		return 1;
	if(feof(File))
		return 1;
	return 0;
}


static int StreamReadCallback(uint8 *Buffer, int szBuffer, void *Parameter)
{
	int i, irNetBuffer, lCopy;
	
	
	LOG_DEBUG("StreamReadCallback(%d)\n", szBuffer);
	
	if(Socket == -1)
		return -1;
	
_again_:
	EnterCriticalSection(&NetCS);
	if(lNetBuffer <= 0)
	{
		LeaveCriticalSection(&NetCS);
		Time_Sleep(10);
		goto _again_;
	}
	
	lCopy = lNetBuffer;
	if(lCopy > szBuffer)
		lCopy = szBuffer;
	
	LOG_DEBUG("lNetBuffer:  %d\n", lNetBuffer);
	LOG_DEBUG("szBuffer:    %d\n", szBuffer);
	LOG_DEBUG("lCopy:       %d\n", lCopy);
	
	irNetBuffer = (iwNetBuffer - lNetBuffer + szNetBuffer) % szNetBuffer;
	for(i=0;i<lCopy;i++)
	{
		Buffer[i] = NetBuffer[irNetBuffer];
		irNetBuffer = (irNetBuffer + 1) % szNetBuffer;
	}
	//memcpy(Buffer, NetBuffer, lCopy);
	//memmove(NetBuffer, NetBuffer + lCopy, lNetBuffer - lCopy);
	lNetBuffer -= lCopy;
	
	LeaveCriticalSection(&NetCS);
	
	return lCopy;
}


static int StreamEOSCallback(void *Parameter)
{
	if(Socket == -1)
		return 1;
	return 0;
}


void PlayFile(char *Filename)
{
	void *MP3Decoder = NULL;
	
	
	File = fopen(Filename, "rb");
	if(!File)
		goto _end_;
	
	IsPlaying = 1;
	
	if(!SoundEngine_Open("/dev/dsp", SOUND_SAMPLE_RATE, 16))
		goto _end_;
	
	StreamHandle = SoundEngine_Stream_Open(SOUND_SAMPLE_RATE);
	if(!StreamHandle)
	{
		LOG_DEBUG("error: SoundEngine_Stream_Open()\n");
		goto _end_;
	}
	
	MP3Decoder = MP3_Open(SOUND_SAMPLE_RATE, WriteCallback, CloseCallback, ReadCallback, EOSCallback, NULL);
	if(!MP3Decoder)
		goto _end_;
	
	while(IsPlaying)
		Time_Sleep(500);
	
	// wait until audio buffer is flushed
	Time_Sleep(2500);
	
_end_:
	if(MP3Decoder)
		MP3_Close(MP3Decoder);
	
	if(StreamHandle)
		SoundEngine_Stream_Close(StreamHandle);
	
	SoundEngine_Close();
	
	if(File)
		fclose(File);
}


int HTTPParser_ParseEx(THTTPParser *Parser, char *Buffer, int szBuffer)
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
		/*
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
		*/
		return 2;
	}
	
	return 1;
}


void PlayHTTP(char *URL)
{
	void *MP3Decoder = NULL;
	int i, iPos, lBuffer, szToWrite, szWrite, szRead, szToRead;
	char Host[64], Path[256], Buffer[4096];
	uint32 dwIP;
	uint16 wPort;
	THTTPParser *HTTPParser = NULL;
	
	
	Socket = Net_OpenTCPSocket();
	if(Socket < 0)
		goto _end_;
	
	iPos = String_IndexOf(URL + 7, '/');
	if(iPos <= 0)
		goto _end_;
	
	snprintf(Host, sizeof(Host) - 1, "%.*s", iPos, URL + 7);
	snprintf(Path, sizeof(Path) - 1, "%s", URL + 7 + iPos);
	
	LOG_DEBUG("host: [%s]\n", Host);
	LOG_DEBUG("path: [%s]\n", Path);
	
	Net_StringToAddr(Host, &dwIP, &wPort);
	
	LOG_DEBUG("connecting\n");
	
	if(!Net_ConnectWithTimeout(Socket, dwIP, wPort, 5000))
	{
		LOG_DEBUG("error: Net_ConnectWithTimeout()\n");
		goto _end_;
	}
	
	LOG_DEBUG("connected\n");
	
	lBuffer = 0;
	lBuffer += snprintf(Buffer + lBuffer, sizeof(Buffer) - lBuffer - 1, "GET %s HTTP/1.1\r\n", Path);
	lBuffer += snprintf(Buffer + lBuffer, sizeof(Buffer) - lBuffer - 1, "User-Agent: Mozilla/4.0 (compatible; MSIE 6.0; Windows NT 5.1; Avant Browser; Avant Browser; .NET CLR 2.0.50727; .NET CLR 1.1.4322)\r\n");
	lBuffer += snprintf(Buffer + lBuffer, sizeof(Buffer) - lBuffer - 1, "Host: %s\r\n", Host);
	lBuffer += snprintf(Buffer + lBuffer, sizeof(Buffer) - lBuffer - 1, "Connection: close\r\n");
	lBuffer += snprintf(Buffer + lBuffer, sizeof(Buffer) - lBuffer - 1, "\r\n");
	
	LOG_DEBUG("writing request\n");
	
	szToWrite = lBuffer;
	while(szToWrite > 0)
	{
		szWrite = Net_Write(Socket, Buffer + lBuffer - szToWrite, szToWrite);
		if(szWrite <= 0)
			goto _end_;
		
		szToWrite -= szWrite;
	}
	
	LOG_DEBUG("reading reply\n");
	
	HTTPParser = HTTPParser_Open(1024);
	if(!HTTPParser)
		goto _end_;
	
	while(1)
	{
		szRead = Net_Read(Socket, Buffer, sizeof(Buffer));
		if(szRead <= 0)
			goto _end_;
		
		if(HTTPParser_ParseEx(HTTPParser, Buffer, szRead) == 2)
			break;
	}
	
	{
		THTTPMsg *Msg;
		
		
		Msg = &HTTPParser->Msg[HTTPParser->lMsg - 1];
		
		//LOG_DEBUG("lBody:       %d\n", Msg->lBody);
		//LOG_DEBUG("lBuffer:     %d\n", HTTPParser->lBuffer);
		//LOG_DEBUG("lProcessed:  %d\n", HTTPParser->lProcessed);
		
		szToRead = HTTPParser->lBuffer - HTTPParser->lProcessed;
		szNetBuffer = szToRead;
		if(szNetBuffer < HTTP_BUFFER_SIZE)
			szNetBuffer = HTTP_BUFFER_SIZE;
		
		NetBuffer = malloc(szNetBuffer);
		lNetBuffer = szToRead;
		memcpy(NetBuffer, HTTPParser->Buffer + HTTPParser->lProcessed, lNetBuffer);
		
		// prefill buffer
		if(lNetBuffer < szNetBuffer / 2)
		{
			szToRead = szNetBuffer / 2 - lNetBuffer;
			
			LOG_DEBUG("pre-caching data (%d/%d bytes)\n", szToRead, szNetBuffer / 2);
			
			while(szToRead > 0)
			{
				szRead = Net_Read(Socket, NetBuffer + lNetBuffer, szToRead);
				if(szRead <= 0)
					goto _end_;
				
				szToRead -= szRead;
				lNetBuffer += szRead;
			}
		}
		//LOG_DEBUG("lNetBuffer:  %d\n", lNetBuffer);
		//LOG_DEBUG("szNetBuffer: %d\n", szNetBuffer);
	}
	
	InitializeCriticalSection(&NetCS);
	
	LOG_DEBUG("starting stream\n");
	
	if(!SoundEngine_Open("/dev/dsp", SOUND_SAMPLE_RATE, 16))
		goto _end_;
	
	StreamHandle = SoundEngine_Stream_Open(SOUND_SAMPLE_RATE);
	if(!StreamHandle)
	{
		LOG_DEBUG("error: SoundEngine_Stream_Open()\n");
		goto _end_;
	}
	
	MP3Decoder = MP3_Open(SOUND_SAMPLE_RATE, WriteCallback, CloseCallback, StreamReadCallback, StreamEOSCallback, NULL);
	if(!MP3Decoder)
		goto _end_;
	
	IsPlaying = 1;
	
	while(1)
	{
		szRead = Net_Read(Socket, Buffer, sizeof(Buffer));
		if(szRead <= 0)
		{
			LOG_DEBUG("error: Net_Read()\n");
			goto _end_;
		}
		
_again_:
		EnterCriticalSection(&NetCS);
		if(lNetBuffer + szRead >= szNetBuffer)
		{
			LeaveCriticalSection(&NetCS);
			Time_Sleep(250);
			goto _again_;
		}
		
		for(i=0;i<szRead;i++)
		{
			NetBuffer[iwNetBuffer] = Buffer[i];
			iwNetBuffer = (iwNetBuffer + 1) % szNetBuffer;
		}
		lNetBuffer += szRead;
		
		LeaveCriticalSection(&NetCS);
	}
	Net_CloseSocket(&Socket);
	Time_Sleep(2500);
	
_end_:
	if(MP3Decoder)
		MP3_Close(MP3Decoder);
	
	if(StreamHandle)
		SoundEngine_Stream_Close(StreamHandle);
	
	SoundEngine_Close();
	
	HTTPParser_Close(HTTPParser);
	Net_CloseSocket(&Socket);
}


int BecomeDaemon(void)
{
	signal(SIGHUP, SIG_IGN);
	signal(SIGUSR1, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	
	int devnull;
	
	/* Make ourselves a daemon. */
	switch(fork())
	{
		case 0:
 			break;
		
		case -1:
		{
			LOG_DEBUG("error: fork");
  			exit(0);
 		}
		
 		default:
		{
  			exit(0);
 		}
	}
	
	setsid();
	
	/* If we're running as a daemon, close the default file descriptors, AFTER forking. */
	
	devnull = open("/dev/null", O_RDWR);
	if(devnull < 0)
		exit(1);
	
	dup2(devnull, STDIN_FILENO);
	dup2(devnull, STDOUT_FILENO);
	dup2(devnull, STDERR_FILENO);
	close(devnull);
	
 	return 1;
}


int main(int nArgs, char **Args)
{
	int Debug = 0;
	char *Input = NULL;
	char *LogFile = NULL;
	int Volume = 75;
	TParser_Arg ArgParser[] = {
		{"-d", "--debug", "enable debug mode", "", &Debug, ARG_TYPE_FLAG, 0},
		{"-i", "--input", "input source", "file:///file http://url", &Input, ARG_TYPE_STRING, 1},
		{"-v", "--volume", "volume to use", "0 to 100", &Volume, ARG_TYPE_INT, 0},
		{"-l", "--log", "log file", "/dev/null", &LogFile, ARG_TYPE_STRING, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	char *Trail = NULL;
	char CmdBuf[256];
	
	
	if(!Parser_GrabArgs(ArgParser, nArgs - 1, Args + 1))
	{
		Parser_GrabArgs(ArgParser, -1, NULL);
		return -1;
	}
	
	{
		TLog Log;
		
		memset(&Log, 0, sizeof(TLog));
		Log.Mode = LOG_AUTO_FLUSH | LOG_SHOW_FILE | LOG_SHOW_LINE | LOG_SHOW_FUNCTION | LOG_SHOW_DATE;
		Log.Padding = 45;
		
		if(LogFile)
			Log.File = fopen(LogFile, "w");
		
		if(!Log.File)
		{
			if(Debug)
				Log.File = stdout;
			else
				Log.File = fopen("/dev/null", "w");
		}
		
		Log_SetDefault(&Log);
	}
	
	if(!Debug)
	{
		if(!BecomeDaemon())
			return 0;
	}
	
	Net_Init();
	
	LOG_DEBUG("using input '%s'\n", Input);
	
	if(Volume < 0)
		Volume = 0;
	if(Volume > 100)
		Volume = 100;
	
	LOG_DEBUG("using volume '%d%%'\n", Volume);
	
	snprintf(CmdBuf, sizeof(CmdBuf) - 1, "audio_mixer set-volume -d /dev/mixer -c main,pcm -v %d > /dev/null 2>&1", Volume);
	system(CmdBuf);
	
	if(String_StartsWithEx(Input, "file://", &Trail))
	{
		LOG_DEBUG("using file '%s'\n", Trail);
		PlayFile(Trail);
	}
	else if(String_StartsWithEx(Input, "http://", &Trail))
	{
		LOG_DEBUG("using http request '%s'\n", Input);
		PlayHTTP(Input);
	}
	else
	{
		LOG_DEBUG("error: invalid source '%s'\n", Input);
	}
	
	snprintf(CmdBuf, sizeof(CmdBuf) - 1, "audio_mixer set-volume -d /dev/mixer -c main,pcm -v 0 > /dev/null 2>&1");
	system(CmdBuf);
	
	Net_Cleanup();
	
	return 0;
}
