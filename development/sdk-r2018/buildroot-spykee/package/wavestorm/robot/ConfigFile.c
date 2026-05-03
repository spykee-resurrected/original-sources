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
#include <unistd.h>

#include <ConfigFile.h>
#include <Strings.h>

#define LINE_SIZE_MAX	1024


TSection * Config_FindSection(TConfiguration *Config, char *Name)
{
	TSection *pSection;
	int i;
	
	if(!Config || !Name)
		return NULL;
	
	for(i=0;i<Config->nSections;i++)
	{
		pSection = Config->Sections[i];
		
		if(strcmp(pSection->Name, Name)==0)
		{
			return pSection;
		}
	}
	return NULL;
}


char *Config_FindInSection(TSection *pSection, char *Attribute)
{
	TAttribute *pAttribute;
	int i;
	
	if(!pSection || !Attribute)
		return NULL;
	
	for(i=0;i<pSection->nAttributes;i++)
	{
		pAttribute = pSection->Attributes[i];
		
		if(strcmp(pAttribute->Name, Attribute) == 0)
			return pAttribute->Value;
	}
	return NULL;
}


static int _Config_ReadLine(char *Buffer, int szBuffer, FILE *File)
{
	if(!Buffer || !File || szBuffer<=0)
		return -1;
	
	Buffer[0] = 0;
	if(!fgets(Buffer, szBuffer, File))
		return -1;
	
	return String_Trim(Buffer, szBuffer);
}


static int _Config_GetSectionName(char *Buffer, int MaxLength)
{
	int iStart, iEnd;
	
	if(!Buffer)
		return -1;
	
	iStart = 1;
	while(Buffer[iStart] == ' ' || Buffer[iStart] == '\t')
	{
		iStart++;
		if(iStart >= MaxLength)
			break;
	}
	
	iEnd=iStart+1;
	while(Buffer[iEnd] != ']')
	{
		iEnd++;
		if(iEnd >= MaxLength)
			break;
	}
	
	iEnd--;
	while(Buffer[iEnd] == ' ' || Buffer[iEnd] == '\t')
	{
		iEnd--;
		if(iEnd <= 0)
			break;
	}
	iEnd++;
	
	memmove(Buffer, Buffer+iStart, iEnd-iStart);
	Buffer[iEnd-iStart] = 0;
	
	return iEnd-iStart;
}


static int _Config_BreakLine(char *Line, char *Attribute, char *Value, int MaxLength)
{
	int i, Length;
	
	if(!Line || !Attribute || !Value)
		return 0;
	
	Length = String_Trim(Line, MaxLength);
	
	for(i=0;i<Length;i++)
	{
		if(Line[i] == '=')
		{
			memcpy(Attribute, Line, i);
			Attribute[i] = 0;
			memcpy(Value, Line+i+1, Length);
			Value[Length-i-1] = 0;
			
			String_Trim(Attribute, MaxLength);
			String_Trim(Value, MaxLength);
			return 1;
		}
	}
	return 0;
}


void Config_Free(TConfiguration *Config)
{
	int i,j;
	
	if(!Config)
		return;
	
	if(Config->Sections)
	{
		for(i=0;i<Config->nSections;i++)
		{
			if(Config->Sections[i])
			{
				if(Config->Sections[i]->Attributes)
				{
					for(j=0;j<Config->Sections[i]->nAttributes;j++)
					{
						if(Config->Sections[i]->Attributes[j])
						{
							if(Config->Sections[i]->Attributes[j]->Name)
								free(Config->Sections[i]->Attributes[j]->Name);
							if(Config->Sections[i]->Attributes[j]->Value)
								free(Config->Sections[i]->Attributes[j]->Value);
							free(Config->Sections[i]->Attributes[j]);
						}
					}
					free(Config->Sections[i]->Attributes);
				}
				
				if(Config->Sections[i]->Name)
					free(Config->Sections[i]->Name);
				
				free(Config->Sections[i]);
			}
		}
		free(Config->Sections);
	}
	free(Config);
}


char * Config_Search(TConfiguration *Config, char *Section, char *Attribute)
{
	int i,j;
	
	if(!Config || !Attribute)
		return NULL;
	
	if(Section)
	{
		// search on one section
		
		for(i=0;i<Config->nSections;i++)
		{
			if(strcmp(Config->Sections[i]->Name, Section)==0)
			{
				for(j=0;j<Config->Sections[i]->nAttributes;j++)
				{
					if(strcmp(Config->Sections[i]->Attributes[j]->Name, Attribute)==0)
					{
						if(Config->Sections[i]->Attributes[j]->Value[0] == 0)
							return NULL;
						else
							return Config->Sections[i]->Attributes[j]->Value;
					}
				}
			}
		}
	}
	else
	{
		// search on all sections
		
		for(i=0;i<Config->nSections;i++)
		{
			for(j=0;j<Config->Sections[i]->nAttributes;j++)
			{
				if(strcmp(Config->Sections[i]->Attributes[j]->Name, Attribute)==0)
				{
					if(Config->Sections[i]->Attributes[j]->Value[0] == 0)
						return NULL;
					else
						return Config->Sections[i]->Attributes[j]->Value;
				}
			}
		}
	}
	
	return NULL;
}


char * Config_SearchEx(TConfiguration *Config, char *Section, char *Attribute, int ID)
{
	int i,j,k;
	
	if(!Config || !Attribute)
		return NULL;
	
	k = 0;
	if(Section)
	{
		// search on one section
		
		for(i=0;i<Config->nSections;i++)
		{
			if(strcmp(Config->Sections[i]->Name, Section)==0)
			{
				for(j=0;j<Config->Sections[i]->nAttributes;j++)
				{
					if(strcmp(Config->Sections[i]->Attributes[j]->Name, Attribute)==0)
					{
						if(Config->Sections[i]->Attributes[j]->Value[0] == 0)
						{
							if(ID == k)
								return NULL;
							k++;
						}
						else
						{
							if(ID == k)
								return Config->Sections[i]->Attributes[j]->Value;
							k++;
						}
					}
				}
			}
		}
	}
	else
	{
		// search on all sections
		
		for(i=0;i<Config->nSections;i++)
		{
			for(j=0;j<Config->Sections[i]->nAttributes;j++)
			{
				if(strcmp(Config->Sections[i]->Attributes[j]->Name, Attribute)==0)
				{
					if(Config->Sections[i]->Attributes[j]->Value[0] == 0)
					{
						if(ID == k)
							return NULL;
						k++;
					}
					else
					{
						if(ID == k)
							return Config->Sections[i]->Attributes[j]->Value;
						k++;
					}
				}
			}
		}
	}
	
	return NULL;
}


/* if Section = NULL, search on only GlobalSection, else search on given Section */
/* Variable is the name of the variable without '$' start character */
char * _Config_SearchVariable(TConfiguration *Config, char *SectionName, char *Variable)
{
	int i,j;
	TSection *Section;
	TAttribute *Attribute;
	
	
	Section = Config->Sections[0];
	for(j=0;j<Section->nAttributes;j++)
	{
		Attribute = Section->Attributes[j];
		
		if(strcmp(&Attribute->Name[1], Variable) == 0 && Attribute->Name[0] == '$')
		{
			if(Attribute->Value[0] == 0)
				return NULL;
			else
				return Attribute->Value;
		}
	}
	
	if(SectionName)
	{
		// search on one section
		
		for(i=0;i<Config->nSections;i++)
		{
			Section = Config->Sections[i];
			
			if(strcmp(Section->Name, SectionName)==0)
			{
				for(j=0;j<Section->nAttributes;j++)
				{
					Attribute = Section->Attributes[j];
					
					if(strcmp(Attribute->Name + 1, Variable)==0 && Attribute->Name[0] == '$')
					{
						if(Attribute->Value[0] == 0)
							return NULL;
						else
							return Attribute->Value;
					}
				}
			}
		}
	}
	
	return NULL;
}


static void _Config_AddAttributeToSection(TSection *Section, char *Attribute, char *Value)
{
	TAttribute **Attributes, *NewAttribute;
	
	
	NewAttribute = (TAttribute*)malloc(sizeof(TAttribute));
	NewAttribute->Name = strdup((Attribute ? Attribute : ""));
	NewAttribute->Value = strdup((Value ? Value : ""));
	
	Attributes = (TAttribute**)malloc((Section->nAttributes + 1) * sizeof(TAttribute*));
	memcpy(Attributes, Section->Attributes, Section->nAttributes * sizeof(TAttribute*));
	Attributes[Section->nAttributes] = NewAttribute;
	
	if(Section->Attributes)
		free(Section->Attributes);
	Section->Attributes = Attributes;
	Section->nAttributes++;
}


static void _Config_AddSection(TConfiguration *Config, TSection *Section)
{
	TSection **Sections;
	
	Sections = (TSection**)malloc((Config->nSections+1) * sizeof(TSection*));
	memcpy(Sections, Config->Sections, Config->nSections * sizeof(TSection*));
	Sections[Config->nSections] = Section;
	
	if(Config->Sections)
		free(Config->Sections);
	Config->Sections = Sections;
	Config->nSections++;
}


static TSection * _Config_NewSection(char *SectionName)
{
	TSection *Section;
	
	if(!SectionName)
		SectionName = "";
	Section = (TSection*)malloc(sizeof(TSection));
	memset(Section, 0, sizeof(TSection));
	
	Section->Name = strdup(SectionName);
	
	return Section;
}


TConfiguration * Config_ReadFromMemory(char * Memory)
{
	char LineBuffer[LINE_SIZE_MAX], Attribute[LINE_SIZE_MAX], Value[LINE_SIZE_MAX];
	int nRead, Length, LineNo;
	TConfiguration *Config;
	TSection *Section, *GlobalSection;
	int i, iFrom, FoundEOS;
	char AbsPath[LINE_SIZE_MAX];
	
	
	Config = (TConfiguration*)malloc(sizeof(TConfiguration));
	memset(Config, 0, sizeof(TConfiguration));
	
	GlobalSection = _Config_NewSection("");
	Section = GlobalSection;
	
	getcwd(AbsPath, sizeof(AbsPath));
	_Config_AddAttributeToSection(GlobalSection, "$ConfigPath", AbsPath);
	
	LineNo = -1;
	i = 0;
	FoundEOS = 0;
	while(1)
	{
		if(FoundEOS)
			break;
		
		iFrom = i;
		LineBuffer[0] = 0;
		while(1)
		{
			if(Memory[i] == '\n' || Memory[i] == 0)
			{
				if(Memory[i] == 0)
					FoundEOS = 1;
				strncpy(LineBuffer, Memory+iFrom, i-iFrom);
				LineBuffer[i-iFrom] = 0;	/* because strncpy sucks */
				i++;
				break;
			}
			i++;
		}
		nRead = String_Trim(LineBuffer, LINE_SIZE_MAX);
		LineNo++;
		
		if(LineBuffer[0] == 0)
			continue;
		
		if(nRead < 0)
			break;
		
		if(nRead == 0)
			continue;
		
		if(LineBuffer[0] == '#' || LineBuffer[0] == ';')
			continue;
		
		if(LineBuffer[0] == '[')
		{
			Length = _Config_GetSectionName(LineBuffer,nRead);
			if(Length <= 0)
			{
				printf("error: invalid section at line %d\n",LineNo);
				continue;
			}
			
			_Config_AddSection(Config, Section);
			Section = _Config_NewSection(LineBuffer);
			continue;
		}
		
		Attribute[0] = 0;
		Value[0] = 0;
		if(_Config_BreakLine(LineBuffer, Attribute, Value, LINE_SIZE_MAX))
		{
			_Config_AddAttributeToSection(Section, Attribute, Value);
			continue;
		}
		
		printf("warning: unhandled attribute at line %d\n", LineNo);
	}
	
	_Config_AddSection(Config, Section);
	
	if(Config->nSections == 0)
	{
		Config_Free(Config);
		return NULL;
	}
	
	return Config;
}


TConfiguration * Config_Read(char * Filename)
{
	FILE *File;
	char LineBuffer[LINE_SIZE_MAX], Attribute[LINE_SIZE_MAX], Value[LINE_SIZE_MAX];
	int nRead, Length, LineNo;
	TConfiguration *Config;
	TSection *Section, *GlobalSection;
	
	
	File = fopen(Filename, "r");
	if(!File)
		return NULL;
	
	Config = (TConfiguration*)malloc(sizeof(TConfiguration));
	memset(Config, 0, sizeof(TConfiguration));
	
	GlobalSection = _Config_NewSection("");
	Section = GlobalSection;
	
	
	LineNo = -1;
	while(!feof(File))
	{
		memset(LineBuffer, 0, sizeof(LineBuffer));
		
		nRead = _Config_ReadLine(LineBuffer, LINE_SIZE_MAX - 1, File);
		LineNo++;
		
		if(nRead < 0)
			break;
		
		if(nRead == 0)
			continue;
		
		if(LineBuffer[0] == '#' || LineBuffer[0] == ';')
			continue;
		
		if(LineBuffer[0] == '[')
		{
			Length = _Config_GetSectionName(LineBuffer, nRead);
			if(Length <= 0)
			{
				printf("error: invalid section at line %d\n", LineNo);
				continue;
			}
			
			_Config_AddSection(Config, Section);
			Section = _Config_NewSection(LineBuffer);
			continue;
		}
		
		Attribute[0] = 0;
		Value[0] = 0;
		if(_Config_BreakLine(LineBuffer, Attribute, Value, LINE_SIZE_MAX))
		{
			_Config_AddAttributeToSection(Section, Attribute, Value);
			continue;
		}
		
		printf("warning: unhandled attribute at line %d\n", LineNo);
	}
	
	fclose(File);
	
	_Config_AddSection(Config, Section);
	
	if(Config->nSections == 0)
	{
		Config_Free(Config);
		return NULL;
	}
	
	return Config;
}


void Config_Dump(TConfiguration *Config)
{
	int i,j;
	
	if(!Config)
		return;
	
	printf("*** ConfigDump ***\n");
	for(i=0;i<Config->nSections;i++)
	{
		printf("Section %d/%d [%s] (%d)\n", i+1, Config->nSections, Config->Sections[i]->Name, Config->Sections[i]->nAttributes);
		for(j=0;j<Config->Sections[i]->nAttributes;j++)
		{
			printf("   [%s] = [%s]\n", Config->Sections[i]->Attributes[j]->Name, Config->Sections[i]->Attributes[j]->Value);
		}
	}
	printf("******************\n");
}


int Config_Set(TConfiguration *Config, char *Section, char *Attribute, char *Value)
{
	int i;
	TSection *pSection;
	
	if(!Config || !Section || !Attribute || !Value)
		return 0;
	
	/* add new section if necessary */
	pSection = Config_FindSection(Config, Section);
	if(!pSection)
	{
		pSection = _Config_NewSection(Section);
		_Config_AddSection(Config, pSection);
	}
	
	/* add new attribute */
	for(i=0;i<pSection->nAttributes;i++)
	{
		if(strcmp(pSection->Attributes[i]->Name, Attribute) == 0)
		{
			free(pSection->Attributes[i]->Value);
			pSection->Attributes[i]->Value = strdup((Value ? Value : ""));
			return 1;
		}
	}
	_Config_AddAttributeToSection(pSection, Attribute, Value);
	return 1;
}


void Config_Unset(TConfiguration *Config, char *Section, char *Attribute)
{
	TSection *pSection;
	int i;
	
	if(!Config || !Attribute)
		return;
	
	pSection = Config_FindSection(Config, Section);
	if(pSection)
	{
		for(i=0;i<pSection->nAttributes;i++)
		{
			if(strcmp(pSection->Attributes[i]->Name, Attribute) == 0)
			{
				int LastParam;
				
				free(pSection->Attributes[i]->Name);
				free(pSection->Attributes[i]->Value);
				free(pSection->Attributes[i]);
				// this solution is faster but makes swap
				LastParam = pSection->nAttributes - 1;
				pSection->Attributes[i] = pSection->Attributes[LastParam];
				pSection->Attributes = realloc(pSection->Attributes, LastParam * sizeof(TAttribute*));
				pSection->nAttributes--;
				return;
			}
		}
	}
}


int Config_Write(TConfiguration *Config, char *Filename)
{
	int i,j;
	FILE *File;
	
	if(!Config || !Filename)
		return 0;
	
	File = fopen(Filename, "w");
	if(!File)
		return 0;
	
	/* write first empty section */
	for(i=0;i<Config->nSections;i++)
	{
		if(Config->Sections[i]->Name[0] != 0)
			continue;
		
		//fprintf(File, "# header section\n");
		//fprintf(File, "# %d attributes\n", Config->Sections[i]->nAttributes);
		for(j=0;j<Config->Sections[i]->nAttributes;j++)
			fprintf(File, "%s = %s\n", Config->Sections[i]->Attributes[j]->Name, Config->Sections[i]->Attributes[j]->Value);
		fprintf(File, "\n");
	}
	
	for(i=0;i<Config->nSections;i++)
	{
		if(Config->Sections[i]->Name[0] == 0)
			continue;
		
		fprintf(File, "[%s]\n", Config->Sections[i]->Name);
		//fprintf(File, "# %d attributes\n", Config->Sections[i]->nAttributes);
		for(j=0;j<Config->Sections[i]->nAttributes;j++)
			fprintf(File, "%s = %s\n", Config->Sections[i]->Attributes[j]->Name, Config->Sections[i]->Attributes[j]->Value);
		fprintf(File, "\n");
	}
	fclose(File);
	return 1;
}


void _Config_TranslateLine(TConfiguration *Config, char *SectionName, TAttribute *Attribute)
{
	int i, j, k, FoundVars;
	char NewLine[LINE_SIZE_MAX];
	
	
	i = 0;
	j = 0;
	FoundVars = 0;
	memset(NewLine, 0, sizeof(NewLine));
	while(Attribute->Value[i])
	{
		if(Attribute->Value[i] == '$')
		{
			if(Attribute->Value[i+1] != '{')
			{
				// invalid variable call, should be a extern variable
				NewLine[j] = Attribute->Value[i];
				i++;
				j++;
				continue;
			}
			k = i+2;
			while(1)
			{
				if(!Attribute->Value[k])
				{
					// invalid variable call, fatal error
					return;
				}
				if(Attribute->Value[k] == '}')
				{
					char *VarName, *VarValue;
					
					FoundVars = 1;
					Attribute->Value[k] = 0;
					VarName = Attribute->Value+i+2;
					i = k+1;
					
					VarValue = _Config_SearchVariable(Config, SectionName, VarName);
					if(VarValue)
					{
						k = 0;
						while(VarValue[k])
						{
							NewLine[j] = VarValue[k];
							k++;
							j++;
						}
					}
					else
					{
						//printf("unknown variable '%s'\n", VarName);
					}
					
					break;
				}
				k++;
			}
			continue;
		}
		
		NewLine[j] = Attribute->Value[i];
		i++;
		j++;
	}
	
	if(FoundVars)
	{
		free(Attribute->Value);
		Attribute->Value = strdup(NewLine);
	}
}


int Config_Translate(TConfiguration *Config)
{
	TSection *pSection;
	TAttribute *Attribute;
	int i,j;
	
	
	for(i=0;i<Config->nSections;i++)
	{
		pSection = Config->Sections[i];
		
		for(j=0;j<pSection->nAttributes;j++)
		{
			Attribute = pSection->Attributes[j];
			_Config_TranslateLine(Config, pSection->Name, Attribute);
		}
	}
	
	return 1;
}
