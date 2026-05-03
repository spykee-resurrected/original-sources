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

#include <CliParser.h>

#define SAFE_NULL_STRING(s)	((s)?(s):"-")

#define USAGE_TYPICAL	-1
#define USAGE_ARG_LIST	-2

static int Mode = PARSER_MODE_NONE;

void Parser_SetMode(int Flags)
{
	Mode = Flags;
}

static void Parser_ArgsUsageTypical(TParser_Arg *ArgParser, int nArgs, char **Args)
{
	char *Tag;
	
	// usage
	while(ArgParser->ShortTag || ArgParser->LongTag)
	{
		Tag = ArgParser->ShortTag;
		if(!Tag)
			Tag = ArgParser->LongTag;
		
		if(!ArgParser->Required)
			printf("[");
		
		if(ArgParser->Type != ARG_TYPE_FLAG)
		{
			printf("%s %s", Tag, ArgParser->TypicalValue);
		}
		else
		{
			printf("%s", Tag);
		}
		
		if(!ArgParser->Required)
			printf("]");
		
		printf(" ");
		
		ArgParser++;
	}
}

static void Parser_ArgsUsageList(TParser_Arg *ArgParser, int nArgs, char **Args)
{
	char cRequired, *ShortTag, *LongTag;
	TParser_Arg *pArgParser;
	int TagLengthMax, ValueLengthMax, Length;
	
	TagLengthMax = 0;
	ValueLengthMax = 0;
	pArgParser = ArgParser;
	while(pArgParser->ShortTag || pArgParser->LongTag)
	{
		if(pArgParser->LongTag)
		{
			Length = strlen(pArgParser->LongTag);
			if(Length > TagLengthMax)
				TagLengthMax = Length;
		}
		if(pArgParser->TypicalValue)
		{
			Length = strlen(pArgParser->TypicalValue);
			if(Length > ValueLengthMax)
				ValueLengthMax = Length;
		}
		pArgParser++;
	}
	
	pArgParser = ArgParser;
	while(pArgParser->ShortTag || pArgParser->LongTag)
	{
		cRequired = ' ';
		if(pArgParser->Required)
			cRequired = '*';
		
		ShortTag = pArgParser->ShortTag;
		if(!ShortTag)
			ShortTag = "  ";
		
		LongTag = pArgParser->LongTag;
		if(!LongTag)
			LongTag = "";
		
		printf("    %c %s %s", cRequired, ShortTag, LongTag);
		
		Length = strlen(pArgParser->LongTag);
		while(Length < TagLengthMax)
		{
			printf(" ");
			Length++;
		}
		
		printf(" ");
		Length = 0;
		if(pArgParser->Type != ARG_TYPE_FLAG && pArgParser->TypicalValue)
		{
			printf("%s", pArgParser->TypicalValue);
			Length = strlen(pArgParser->TypicalValue);
		}
		
		while(Length < ValueLengthMax)
		{
			printf(" ");
			Length++;
		}
		
		printf("   (%s)\n", pArgParser->Description);
		
		pArgParser++;
	}
}


int Parser_GrabArgs(TParser_Arg *ArgParser, int nArgs, char **Args)
{
	int i, iArgs, Match;
	TParser_Arg *Arg;
	char *Tag;
	
	
	if((nArgs < 0 || !Args) && !(Mode & PARSER_MODE_NODISPLAY))
	{
		switch(nArgs)
		{
			case USAGE_TYPICAL:
				Parser_ArgsUsageTypical(ArgParser, nArgs, Args);
				break;
			case USAGE_ARG_LIST:
				Parser_ArgsUsageList(ArgParser, nArgs, Args);
				break;
			default:
				break;
		}
		return 0;
	}
	
	// load arguments
	i = 0;
	iArgs = 0;
	while(1)
	{
		// all arguments processed
		if(iArgs >= nArgs)
			break;
		
		Match = 0;
		Arg = &ArgParser[i];
		
		Tag = Args[iArgs];
		
		if(!Arg->ShortTag && !Arg->LongTag)
		{
			if(!(Mode & PARSER_MODE_NODISPLAY))
				printf("unknown argument '%s'\n", Tag);
			return 0;
		}
		
		if(Arg->ShortTag)
		{
			if(strcmp(Tag, Arg->ShortTag) == 0)
				Match = 1;
		}
		if(Arg->LongTag)
		{
			if(strcmp(Tag, Arg->LongTag) == 0)
				Match = 1;
		}
		
		if(Match)
		{
			switch(Arg->Type)
			{
				case ARG_TYPE_STRING:
				{
					char **pMem;
					
					if(!Arg->pMem)
					{
						if(!(Mode & PARSER_MODE_NODISPLAY))
							printf("error: null memory pointer\n");
						return 0;
					}
					if(iArgs + 1 >= nArgs)
					{
						if(!(Mode & PARSER_MODE_NODISPLAY))
						{
							printf("argument missing for option %s\n", Tag);
							Parser_ArgsUsageList(ArgParser, nArgs, Args);
						}
						return 0;
					}
					pMem = (char**)Arg->pMem;
					*pMem = Args[iArgs + 1];
					Arg->Set = 1;
					// next
					i = 0;
					iArgs += 2;
					break;
				}
				
				case ARG_TYPE_INT:
				{
					int *pMem;
					
					if(!Arg->pMem)
					{
						if(!(Mode & PARSER_MODE_NODISPLAY))
							printf("error: null memory pointer\n");
						return 0;
					}
					if(iArgs + 1 >= nArgs)
					{
						if(!(Mode & PARSER_MODE_NODISPLAY))
						{
							printf("argument missing for option %s\n", Tag);
							Parser_ArgsUsageList(ArgParser, nArgs, Args);
						}
						return 0;
					}
					pMem = (int*)Arg->pMem;
					*pMem = atoi(Args[iArgs + 1]);
					Arg->Set = 1;
					// next
					i = 0;
					iArgs += 2;
					break;
				}
				
				case ARG_TYPE_FLAG:
				{
					int *pMem;
					
					if(!Arg->pMem)
					{
						if(!(Mode & PARSER_MODE_NODISPLAY))
							printf("error: null memory pointer\n");
						return 0;
					}
					
					pMem = (int*)Arg->pMem;
					*pMem = 1;
					Arg->Set = 1;
					// next
					i = 0;
					iArgs += 1;
					break;
				}
				
				default:
					break;
			}
		}
		else
		{
			i++;
		}
	}
	
	// check required arguments
	i = 0;
	while(1)
	{
		Arg = &ArgParser[i];
		
		if(!Arg->ShortTag && !Arg->LongTag)
			break;
		
		Tag = Arg->ShortTag;
		if(!Tag)
			Tag = Arg->LongTag;
		
		if(Arg->Required && !Arg->Set)
		{
			if(!(Mode & PARSER_MODE_NODISPLAY))
			{
				printf("missing required option %s\n", Tag);
				Parser_ArgsUsageList(ArgParser, nArgs, Args);
			}
			return 0;
		}
		
		i++;
	}
	
	return 1;
}


static void Parser_Usage(char *ProgName, TParser_Command *Commands)
{
	printf("Usage: %s <command> [command_args]\n", ProgName);
	printf("\n");
	
	while(Commands->Command)
	{
		if(Commands->Function)
		{
			printf("command: %s\n", Commands->Command);
			
			printf("  typical usage: %s %s ", ProgName, Commands->Command);
			Commands->Function(USAGE_TYPICAL, NULL);
			printf("\n");
			
			printf("  full arguments list:\n");
			Commands->Function(USAGE_ARG_LIST, NULL);
			printf("\n");
		}
		printf("\n");
		Commands++;
	}
}

void Parser_NoCommandUsage(char *ProgName, TParser_Arg *ArgParser)
{
	printf("Usage: %s [args]\n", ProgName);
	printf("\n");
	
	printf("typical usage: %s ", ProgName);
	Parser_GrabArgs(ArgParser, USAGE_TYPICAL, NULL);
	printf("\n");
	
	printf("full arguments list:\n");
	Parser_GrabArgs(ArgParser, USAGE_ARG_LIST, NULL);
	printf("\n");
	
	printf("\n");
}

int Parser_Exec(int nArgs, char **Args, TParser_Command *Commands)
{
	char *Command;
	TParser_Command *pCommands;
	
	if(nArgs < 2)
	{
		// show usage
		if(!(Mode & PARSER_MODE_NODISPLAY))
			Parser_Usage(Args[0], Commands);
		return 0;
	}
	
	Command = Args[1];
	pCommands = Commands;
	while(pCommands->Command)
	{
		if(strcmp(Command, pCommands->Command) == 0)
		{
			if(!pCommands->Function)
			{
				if(!(Mode & PARSER_MODE_NODISPLAY))
					printf("error: null function for built-in command '%s'\n", Command);
				return 0;
			}
			return pCommands->Function(nArgs - 2, Args + 2);
		}
		pCommands++;
	}
	
	Parser_Usage(Args[0], Commands);
	return 0;
}


#if 0

int Cmd_Test(int nArgs, char **Args)
{
	char *Input, *Output, *Filename;
	int i, FrameRate, nFrames, Width, Height, szFrameBuffer, VidLenMs;
	TParser_Arg ArgParser[] = {
		{"-i",	"--input",	"input file", "file.dat", &Input, ARG_TYPE_STRING, 1},
		{"-o",	"--output",	"output file", "file.dat", &Output, ARG_TYPE_STRING, 1},
		{NULL,	"--fps",	"frames rate", "15", &FrameRate, ARG_TYPE_INT, 1},
		{"-v",	"--verbose",	"be really verbose", NULL, NULL, ARG_TYPE_FLAG, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	
	if(!Parser_GrabArgs(ArgParser, nArgs, Args))
		return 0;
	
	return 0;
}

int main(int nArgs, char **Args)
{
	TParser_Command Commands[] = {
		{"test", Cmd_Test},
		{NULL, NULL}
	};
	
	return Parser_Exec(nArgs, Args, Commands);
}

#endif
