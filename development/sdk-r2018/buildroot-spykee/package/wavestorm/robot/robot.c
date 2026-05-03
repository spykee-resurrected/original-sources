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
#include <dirent.h>

#include "log-syslog.h"
#undef LOG_DEBUG

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/time.h>
#include <sys/ioctl.h>

#include <Types.h>
#include <NetHelpers.h>
#include <Robot.h>
#include <Strings.h>
#include <Macros.h>
#include <Threads.h>
#include <Discover.h>
#include <Accounts.h>
#include <Protocol.h>
#ifdef EMBEDDED
#include <VideoDeviceOV530.h>
#else
#include <VideoDevice.h>
#endif
#include <MP3.h>
#include <SoundEngine.h>
#include <Audio.h>
#include <Cfg.h>
#include <Log.h>
#include <ConfigFile.h>
#include <VFC.h>
#include <CliParser.h>
#include <Engine.h>
#include <Robot.Music.h>
#include <Robot.AudioCompressor.h>
#include <MoveFilter.h>
#include <FileSystem.h>
#include <BitrateEstimator.h>
#include <TimeTools.h>
#include <IPHelpers.h>
#include <sys/resource.h>
#include <Robot.Connection.h>

#include "misc.h"

#define NVRamCommit()	cfg_commit()
#define NVRamInit()		cfg_init()
#define NVRamSet(k,v)	cfg_set(k,v)
#define NVRamUnset(k)	cfg_rm(k)
#define NVRamGet(k)		cfg_get(k)
#define NVRamSuccess	0

#define LOCK(u)		EnterCriticalSection(u)
#define UNLOCK(u)	LeaveCriticalSection(u)

//int Server_Msg_Auth(char *pLogin, int *Error);


#define NOW()		time(NULL)

#define POWER_UPDATE_DELAY	2

#define DEFAULT_VOLUME 70

#ifdef EMBEDDED
#define Set_Led         _IOW('u',107,int)
void *VideoDevice = NULL;
#endif

static int Play_Sound_ID(int ID);

/* config variables */
char *SoftwareVersion = NULL;
char *Serial = NULL;
char *UID = NULL;
char *RemoteUID = NULL;
char *RemotePassword = NULL;
int VolumeFactor100, VolumeOffset100;
char *AudioMixerDevice = NULL;
char *AudioInputDevice = NULL;
char *AudioOutputDevice = NULL;
char *VideoCaptureDevice = NULL;
char *AccountList = NULL;
char *SoundEvent6_File = NULL;
char *SoundEvent7_File = NULL;
int AllowDirectRemote = 0;
int GodMode = 0;
char *SSLDHFile = NULL;
char *SSLCipher = NULL;
char *NatTravServer = NULL;
char *NatTravTCPPorts = NULL;
char *NatTravUDPPorts = NULL;
char *NatTravPortForwardingRule = NULL;
int	DefaultWifiChannel = 1;

CRITICAL_SECTION EventCS;
CRITICAL_SECTION ConfigCS;
char *ConnectedUser = NULL;

BYTE NetBuffer[PACKET_DATA_SIZE_MAX];
int lNetBuffer = 0;

BYTE JPEGFrames[2][IMG_SIZE_RGB24];
int lJPEGFrames[2];
int JPEGCurrent = 0; 
int szJPEGFrame = 0;
int Event_JPEGFrame = 0;
void *hVideoThread = NULL;
void *hResetVideoThread = NULL;

void *SoundEvent0_Handle = NULL;
void *SoundEvent1_Handle = NULL;
void *SoundEvent2_Handle = NULL;
void *SoundEvent3_Handle = NULL;
void *SoundEvent4_Handle = NULL;
void *SoundEvent5_Handle = NULL;
void *SoundEvent6_Handle = NULL;
void *SoundEvent7_Handle = NULL;
void *SoundEventSnapshot_Handle = NULL;
void *SoundEventRecord_Handle = NULL;
void *SoundEventConnected_Handle = NULL;

FILE *RecvFile = NULL;
int Event_MusicClosed = 0;
int Mute = 0;
int EnableVideo = 0;
int EnableAudioIn = 0;
int DoExit = 0;
int Charging = 0;
int LastBatteryLevelSendTime = 0;
int BatteryLevel = 100;
int Activated = 1;
int EngineSocket = -1;
int IsRecording = 0;
int UseRemoteQVGA = 0;
int BatteryOff = 0;
int SendBatteryOff = 0;

// for statistics only
#ifdef DEBUG
#define USE_STATS
#endif

#ifdef USE_STATS
int Framerate_VideoCaptured = 0;
int Framerate_VideoSent = 0;
uint32 Bitrate_VideoCaptured = 0;
uint32 Bitrate_VideoSent = 0;
uint32 Bitrate_SoundCaptured = 0;
uint32 Bitrate_SoundSent = 0;
uint32 Bitrate_SoundReceived = 0;
uint32 Bitrate_OtherReceived = 0;
uint32 Bitrate_OtherSent = 0;
uint32 Bitrate_AllReceived = 0;
uint32 Bitrate_AllSent = 0;
uint32 dwLastDisplayed = 0;

TBitrateEstimator *BEVideoFrameSent = NULL;
TBitrateEstimator *BEVideoSent = NULL;
TBitrateEstimator *BESoundCaptured = NULL;
TBitrateEstimator *BESoundSent = NULL;
TBitrateEstimator *BESoundReceived = NULL;
TBitrateEstimator *BEOtherReceived = NULL;
TBitrateEstimator *BEOtherSent = NULL;

FILE *StatsFile = NULL;
int lStatsFile = 0;

char *ByteRateToStringKB(uint32 dwByteRate, char *TmpBuf, int szTmpBuf)
{
	int RateInt = (int)(dwByteRate / 1024);
	int RateDec = (int)((dwByteRate % 1024) * 1000 / 1024);
	
	snprintf(TmpBuf, szTmpBuf - 1, "%d.%03d", RateInt, RateDec);
	
	return TmpBuf;
}

#endif


/*
	Other message management
*/

#define LED_USER_CONNECTED 1
#define LED_USER_DISCONNECTED 2
#define LED_USER_LEFT 3
#define LED_USER_RIGHT 4
#define LED_USER_FLASH 5
#define LED_USER_JINGLE_0 6
#define LED_USER_JINGLE_1 7
#define LED_USER_JINGLE_2 8
#define LED_USER_JINGLE_3 9
#define LED_USER_JINGLE_4 10
#define LED_USER_JINGLE_5 11

#define LED_PORT 1235

#define OV530_VENDOR  0x05a9
#define OV530_PRODUCT 0x4519

int camera_ok(void) {
	DIR *dir;
	struct dirent *dirent;
	char filename[256];
	int fd;
	char buf_int[32];
	int idVendor, idProduct;

	dir = opendir("/sys/bus/usb/devices");
	if (dir == NULL)
		return 0;

	while ((dirent = readdir(dir)) != NULL) {
		snprintf(filename, 256, "/sys/bus/usb/devices/%s/idVendor", dirent->d_name);
		if ((fd = open(filename, O_RDONLY)) == -1) {
			continue;
		}
		if (read(fd, buf_int, sizeof(buf_int)) == -1) {
			goto while_err;
		}
		errno = 0;
		idVendor = strtol(buf_int, NULL, 16);
		if (errno != 0) {
			goto while_err;
		}
		close(fd);
		snprintf(filename, 256, "/sys/bus/usb/devices/%s/idProduct", dirent->d_name);
		if ((fd = open(filename, O_RDONLY)) == -1) {
			continue;
		}
		if (read(fd, buf_int, sizeof(buf_int)) == -1) {
			goto while_err;
		}
		errno = 0;
		idProduct = strtol(buf_int, NULL, 16);
		if (errno != 0) {
			goto while_err;
		}
		if (idVendor == OV530_VENDOR && idProduct == OV530_PRODUCT) {
			close(fd);
			closedir(dir);
			return 1;
		}
	  while_err:
		close(fd);
	}

	closedir(dir);
	return 0;
}


void Led_State_Update(int state, int data) {
	int led_socket;
	struct sockaddr_in addr;
	char msg[32];
	int to_send = 1;
	
	led_socket = socket(PF_INET, SOCK_DGRAM, 0);
	if (led_socket == -1) {
		LOG_DEBUG("socket");
		return;	
	}
	set_cloexec_flag(led_socket, 1);
	
	addr.sin_family = AF_INET;
	addr.sin_port = htons(LED_PORT);
	inet_aton("127.0.0.1", &addr.sin_addr);
	
	memset(msg, 0, sizeof(msg));
	
	switch (state) {
		case LED_USER_CONNECTED:
			snprintf(msg, 31, "console_connected");
			break;
		case LED_USER_DISCONNECTED:
			snprintf(msg, 31, "console_disconnected");
			break;
		case LED_USER_LEFT:
			snprintf(msg, 31, "led switch 0 %d", data);
			sendto(led_socket, msg, sizeof(msg), 0, (struct sockaddr *) &addr, sizeof(struct sockaddr_in));
			snprintf(msg, 31, "led switch 3 %d", data);
			break;
		case LED_USER_RIGHT:
			snprintf(msg, 31, "led switch 1 %d", data);
			sendto(led_socket, msg, sizeof(msg), 0, (struct sockaddr *) &addr, sizeof(struct sockaddr_in));
			snprintf(msg, 31, "led switch 2 %d", data);
			break;
		case LED_USER_FLASH:
			to_send = 0;
#ifdef EMBEDDED
			LOCK(&EventCS);
			if (VideoDevice != NULL) {
				ioctl(((TVideoDeviceOV530 *) VideoDevice)->FD, Set_Led, &data);		
			}
			UNLOCK(&EventCS);
#endif
			break;
		case LED_USER_JINGLE_0:
			snprintf(msg, 31, "jingle 2");
			break;
		case LED_USER_JINGLE_1:
			snprintf(msg, 31, "jingle 3");
			break;
		case LED_USER_JINGLE_2:
			snprintf(msg, 31, "jingle 4");
			break;
		case LED_USER_JINGLE_3:
			snprintf(msg, 31, "jingle 1");
			break;
		case LED_USER_JINGLE_4:
			snprintf(msg, 31, "jingle 5");
			break;
		case LED_USER_JINGLE_5:
			snprintf(msg, 31, "jingle 6");
			break;
		default:
			to_send = 0;
			break;	
	}
			
	if (to_send) {
		sendto(led_socket, msg, sizeof(msg), 0, (struct sockaddr *) &addr, sizeof(struct sockaddr_in));	
	}
	
	close(led_socket);
	
	return;
}


int SpeakerRunning = 0;
void *SpeakerOutHandle = NULL;
#define VOIP_STREAM_SAMPLES		(SOUND_SAMPLE_RATE / 4)
int SpeakerOutBuffer[VOIP_STREAM_SAMPLES];
BYTE AudioInBuffer[(SOUND_SAMPLE_RATE * SOUND_BITS_PER_SAMPLE / 8)];	// 1 second buffer
int lAudioInBuffer = 0;
CRITICAL_SECTION AudioInCS;
int Event_AudioIn = 0;
TAudioDevice *AudioIn = NULL;

FILE *AudioInCaptured = NULL;

#define CHUNCK_SIZE		1000
int iMean = 0;
int iAmplify100 = 100;

static void AudioInFilter_ProcessChunck(short *Buffer, int lBuffer)
{
	int i, s, _Mean, _Max, _Min, _Range, _Amplify100;
	
	
	// calculate new mean
	_Mean = 0;
	_Max = -32000;
	_Min = 32000;
	for(i=0;i<lBuffer;i++)
	{
		s = (int)Buffer[i];
		
		if(_Max < s)
			_Max = s;
		
		if(_Min > s)
			_Min = s;
		
		_Mean += s;
	}
	_Mean /= lBuffer;
	
	//printf("chunck _Mean: %d\n", _Mean);
	
	// update old mean
	iMean = (75 * iMean + 25 * _Mean) / 100;
	
	// update amplify value
	_Range = _Max - _Min;
	_Amplify100 = (32000 * 100) / _Range;
	
	//printf("chunck _Range: %d\n", _Range);
	//printf("chunck _Amplify100: %d\n", _Amplify100);
	
	iAmplify100 = (75 * iAmplify100 + 25 * _Amplify100) / 100;
	if(iAmplify100 < 25)
		iAmplify100 = 25;
	if(iAmplify100 > 400)
		iAmplify100 = 400;
	
	//printf("iMean: %d\n", iMean);
	//printf("iAmplify100: %d\n", iAmplify100);
	
	// remove bias
	for(i=0;i<lBuffer;i++)
	{
		s = (int)Buffer[i];
		
		s = (s - iMean) * iAmplify100 / 100;
		
		Buffer[i] = (short)s;
	}
}

#define MIN(u,v) ((u)<(v)?(u):(v))

static void AudioInFilter_Process(short *Buffer, int lBuffer)
{
	int i, n;
	
	// cut processing into CHUNCK_SIZE samples chunks
	n = lBuffer / CHUNCK_SIZE;
	for(i=0;i<n;i++)
		AudioInFilter_ProcessChunck(Buffer + CHUNCK_SIZE * i, MIN(CHUNCK_SIZE, lBuffer - CHUNCK_SIZE * i));
}

int Micro_AudioInCallback(BYTE *Buffer, int szBuffer, int BitsPerSamples)
{
	int SendEvent = 1, szCopy;
	
	
	//TRACE();
	
	if(AudioInCaptured)
		fwrite(Buffer, 1, szBuffer, AudioInCaptured);
	
	// apply filter
	AudioInFilter_Process((short*)Buffer, szBuffer * 8 / BitsPerSamples);
	
	// we can copy this buffer, because the buffers have the same size
	szCopy = szBuffer;
	LOCK(&AudioInCS);
	
	if(Connection_IsLocal())
	{
		// raw 16b/16kHz
		if(lAudioInBuffer + szBuffer > sizeof(AudioInBuffer))
		{
			LOG_DEBUG("micro: warning: not enough space (%d+%d/%d)\n", lAudioInBuffer, szBuffer, sizeof(AudioInBuffer));
			szCopy = sizeof(AudioInBuffer) - lAudioInBuffer;
		}
		
		memcpy(AudioInBuffer + lAudioInBuffer, Buffer, szCopy);
		lAudioInBuffer += szCopy;
		
#ifdef USE_STATS
		BitrateEstimator_Update(BESoundCaptured, szBuffer);
		Bitrate_SoundCaptured = BESoundCaptured->dwAvgByteRateF0;
#endif
	}
	else
	{
		lAudioInBuffer += AudioCompressor_CompressFrame(Buffer, szBuffer, AudioInBuffer + lAudioInBuffer, sizeof(AudioInBuffer) - lAudioInBuffer);
		
#ifdef USE_STATS
		BitrateEstimator_Update(BESoundCaptured, szBuffer / 4);
		Bitrate_SoundCaptured = BESoundCaptured->dwAvgByteRateF0;
#endif
	}
	
	Event_AudioIn = SendEvent;
	
	/*
	// skip raise another event, if previous was delayed
	if(Event_AudioIn)
	{
		LOG_DEBUG("micro: audio event already sent\n");
		SendEvent = 0;
	}
	*/
	
	UNLOCK(&AudioInCS);
	
	/*
	if(SendEvent)
	{
		// then rise an event
		Event_AudioIn = 1;
	}
	*/
	
	return 1;
}


int Micro_Start(void)
{
	TRACE();
	
#ifdef HAVE_SOUND
	//AudioInCaptured = fopen("audio.in.captured.raw", "wb");
	AudioIn = Audio_In_Open(AudioInputDevice, SOUND_SAMPLE_RATE, SOUND_BITS_PER_SAMPLE, (SOUND_SAMPLE_RATE * SOUND_BITS_PER_SAMPLE / 8) / 16, Micro_AudioInCallback);
#endif
	return 1;
}


void Micro_Stop(void)
{
	TRACE();
	
#ifdef HAVE_SOUND
	Audio_In_Close(AudioIn);
	AudioIn = NULL;
	Event_AudioIn = 0;
	lAudioInBuffer = 0;
	
	if(AudioInCaptured)
	{
		fclose(AudioInCaptured);
		AudioInCaptured = NULL;
	}
#endif
}


static FILE *AudioOutReceivedFile = NULL;

int Speaker_Start(void)
{
	LOG_DEBUG("speaker: starting\n");
	
#ifdef HAVE_SOUND
	if(SpeakerRunning)
	{
		LOG_DEBUG("speaker already started\n");
		return 1;
	}
	
	SpeakerOutHandle = SoundEngine_Stream_Open(VOIP_STREAM_SAMPLES);
	if(!SpeakerOutHandle)
	{
		LOG_DEBUG("error: opening stream\n");
		return 0;
	}
	
	SpeakerRunning = 1;
	
	// write small amont of empty data
	{
		int Buffer[VOIP_STREAM_SAMPLES / 2];
		
		memset(Buffer, 0, sizeof(Buffer));
		//SoundEngine_Stream_Write(SpeakerOutHandle, Buffer, VOIP_STREAM_SAMPLES / 2, 1);
		SoundEngine_Stream_Write(SpeakerOutHandle, Buffer, VOIP_STREAM_SAMPLES / 4, 1);
	}
	
	//AudioOutReceivedFile = fopen("audio.out.received.raw", "wb");
#endif
	return 1;
}


void Speaker_Init(void)
{
	InitializeCriticalSection(&AudioInCS);
}



int Speaker_Stop(void)
{
	LOG_DEBUG("speaker: stopping\n");
	
#ifdef HAVE_SOUND
	if(!SpeakerRunning)
	{
		LOG_DEBUG("speaker was not running\n");
		return 1;
	}
	
	SoundEngine_Stream_Close(SpeakerOutHandle);
	SpeakerOutHandle = NULL;
	
	SpeakerRunning = 0;
	
	if(AudioOutReceivedFile)
	{
		fclose(AudioOutReceivedFile);
		AudioOutReceivedFile = NULL;
	}
#endif
	return 1;
}


void Speaker_Write(BYTE *Buffer, int szBuffer)
{
	int i, j;
	short *Buffer16;
	
	
	if(AudioOutReceivedFile)
		fwrite(Buffer, 1, szBuffer, AudioOutReceivedFile);
	
	if(!SpeakerRunning)
	{
		LOG_DEBUG("speaker: cancel %d bytes of output data\n", szBuffer);
		return;
	}
	
	LOG_DEBUG("write audio out %d samples\n", szBuffer / 2);
	
	// convert short => int
	i = 0;
	j = 0;
	Buffer16 = (short*)Buffer;
	while(i < szBuffer / 2)
	{
		SpeakerOutBuffer[j] = (int)Buffer16[i];
		i++;
		j++;
		if(j >= VOIP_STREAM_SAMPLES)
		{
			// flush data
			SoundEngine_Stream_Write(SpeakerOutHandle, SpeakerOutBuffer, j, 1);
			j = 0;
		}
	}
	
	if(j > 0)
		SoundEngine_Stream_Write(SpeakerOutHandle, SpeakerOutBuffer, j, 1);
	
	/*
	// this is ugly, but it works...
	if(Mute)
		memset(Buffer, 0, szBuffer);
	*/
}

/*
	MP3 sound management
*/

typedef struct
{
	FILE *File;
	int Closed;
	
	int *Buffer;
	int nsBuffer;	// number of samples in buffer
	int nszBuffer;	// size of buffer in samples
	
}TMP3SoundInfo;


int Sound_WriteCallback(int *Buffer, int nsBuffer, void *Parameter)
{
	TMP3SoundInfo *pInfo = (TMP3SoundInfo*)Parameter;
	
	
	//TRACE();
	
_again_:
	if(pInfo->nsBuffer + nsBuffer >= pInfo->nszBuffer)
	{
		pInfo->nszBuffer *= 2;
		pInfo->Buffer = realloc(pInfo->Buffer, pInfo->nszBuffer * sizeof(int));
		
		goto _again_;
	}
	
	memcpy(pInfo->Buffer + pInfo->nsBuffer, Buffer, nsBuffer * sizeof(int));
	pInfo->nsBuffer += nsBuffer;
	
	return 1;
}


void Sound_CloseCallback(void *Parameter)
{
	//TRACE();
	
	TMP3SoundInfo *pInfo = (TMP3SoundInfo*)Parameter;
	pInfo->Closed = 1;
}


int Sound_Load(char *Filename, void **pHandle)
{
	void *MP3Handle, *SoundHandle;
	TMP3SoundInfo Info;
	
	
	TRACE();
	
	// pre-allocate buffer, 64 k samples should be enough (= 128 ko in raw[16b], 256 in int)
	memset(&Info, 0, sizeof(Info));
	Info.nszBuffer = 64*1024;
	Info.Buffer = malloc(Info.nszBuffer * sizeof(int));
	Info.Closed = 0;
	
	// debug
	/*
	{
		char Buffer[256];
		
		sprintf(Buffer, "%s.raw", Filename);
		Info.File = fopen(Buffer, "wb");
	}
	*/
	
	MP3Handle = MP3_Open(Filename, SOUND_SAMPLE_RATE, Sound_WriteCallback, Sound_CloseCallback, &Info);
	if(!MP3Handle)
	{
		LOG_DEBUG("error: opening mp3 file\n");
		goto _error_;
	}
	
	while(!Info.Closed)
	{
		LOG_DEBUG("%s:%d:%s(): wait\n", __FILE__, __LINE__, __FUNCTION__);
		Time_Sleep(100);
	}
	
	MP3_Close(MP3Handle);
	
	/*
	if(Info.File)
	{
		fclose(Info.File);
		Info.File = NULL;
	}
	*/
	
	if(!Info.nsBuffer)
	{
		LOG_DEBUG("error: mp3 is empty\n");
		goto _error_;
	}
	
	
	SoundHandle = SoundEngine_Sound_OpenRawMemory(Info.Buffer, Info.nsBuffer);
	/* not used anymore */
	
#if 0
	/* dump buffer for debug purposes */
	{
		char path[256];
		int fd;
		
		snprintf(path, 256, "%s.raw", Filename);
		fd = open(path, O_WRONLY|O_CREAT);
		if (fd < 0) {
			log_perror(LOG_ERR, "open");
		} else {
			write(fd, Info.Buffer, Info.nsBuffer*4);
			close(fd);
		}
	}
#endif	
	
	free(Info.Buffer);

	if(!SoundHandle)
	{
		LOG_DEBUG("error: opening sound handle\n");
		goto _error_;
	}
	
	*pHandle = SoundHandle;
	
	return 1;
	
_error_:
	if(Info.Buffer)
		free(Info.Buffer);
	
	return 0;
}


void Sound_Unload(void **pHandle)
{
	if(pHandle)
	{
		if(*pHandle)
		{
			SoundEngine_Sound_Close(*pHandle);
			*pHandle = NULL;
		}
	}
}

/*
	Config functions
*/

typedef struct
{
	char *	Attribute;
	char **	Value;
	int		Required;
	char *	DefaultValue;
	
}TConfigLoader;

// one time load function, never use twice
int Config_Load(void)
{
	char *_UID = NULL;
	char *_AccountList = NULL;
	char *SoundEvent0_File = NULL;
	char *SoundEvent1_File = NULL;
	char *SoundEvent2_File = NULL;
	char *SoundEvent3_File = NULL;
	char *SoundEvent4_File = NULL;
	char *SoundEvent5_File = NULL;
	char *_SoundEvent6_File = NULL;
	char *_SoundEvent7_File = NULL;
	char *SoundEventSnapshot_File = NULL;
	char *SoundEventRecord_File = NULL;
	char *SoundEventConnected_File = NULL;
	char *StrVolumeFactor100 = NULL, *StrVolumeOffset100 = NULL;
	char *_AudioMixerDevice = NULL;
	char *_AudioInputDevice = NULL;
	char *_AudioOutputDevice = NULL;
	char *_VideoCaptureDevice = NULL;
	char *StrDirectRemote = NULL;
	char *_RemoteUID = NULL;
	char *_RemotePassword = NULL;
	char *_SSLDHFile = NULL;
	char *_SSLCipher = NULL;
	char *_NatTravServer = NULL;
	char *_NatTravTCPPorts = NULL;
	char *_NatTravUDPPorts = NULL;
	char *_NatTravPortForwardingRule = NULL;
	char *_DefaultWifiChannel = NULL;
	char *_RemoteImageFormat = NULL;
	char *_GodMode = NULL;
	TConfigLoader ConfigLoader[] = {
		{"uid", &_UID, 1, NULL},
		{"accounts", &_AccountList, 1, ADMIN_ACCOUNT ":" ADMIN_ACCOUNT},
		{"sound-event0", &SoundEvent0_File, 1, SOUND_DIR "sounds/alarm.mp3"},
		{"sound-event1", &SoundEvent1_File, 1, SOUND_DIR "sounds/bomb.mp3"},
		{"sound-event2", &SoundEvent2_File, 1, SOUND_DIR "sounds/lazer.mp3"},
		{"sound-event3", &SoundEvent3_File, 1, SOUND_DIR "sounds/ah-ah-ah.mp3"},
		{"sound-event4", &SoundEvent4_File, 1, SOUND_DIR "sounds/engine.mp3"},
		{"sound-event5", &SoundEvent5_File, 1, SOUND_DIR "sounds/robot.mp3"},
		{"sound-event6", &_SoundEvent6_File, 1, MP3_DIR "user0.mp3"},
		{"sound-event7", &_SoundEvent7_File, 1, MP3_DIR "user1.mp3"},
		{"sound-snapshot", &SoundEventSnapshot_File, 1, SOUND_DIR "sounds/camera.mp3"},
		{"sound-record", &SoundEventRecord_File, 1, SOUND_DIR "sounds/bip.mp3"},
		{"sound-connected", &SoundEventConnected_File, 1, SOUND_DIR "sounds/connected.mp3"},
		{"volume-factor100", &StrVolumeFactor100, 0, NULL},
		{"volume-offset100", &StrVolumeOffset100, 0, NULL},
		
		{"audio-mixer-device", &_AudioMixerDevice, 1, "/dev/mixer"},
		{"audio-input-device", &_AudioInputDevice, 1, "/dev/dsp"},
		{"audio-output-device", &_AudioOutputDevice, 1, "/dev/dsp"},
		{"video-capture-device", &_VideoCaptureDevice, 1, "/dev/video"},
		
		{"direct-remote", &StrDirectRemote, 0, NULL},
		{"remote-uid", &_RemoteUID, 1, ""},
		{"remote-password", &_RemotePassword, 1, ""},
		
		{"ssl-cipher", &_SSLCipher, 1, "ADH-AES256-SHA"},
		{"ssl-dh-file", &_SSLDHFile, 1, "/etc/dh1024.pem"},
		
		{"nattrav-server", &_NatTravServer, 1, "cb1.spykeeworld.com,cb2.spykeeworld.com"},
		{"nattrav-tcp-ports", &_NatTravTCPPorts, 1, "15951"},
		{"nattrav-udp-ports", &_NatTravUDPPorts, 1, "15951"},
		{"nattrav-forward-ports", &_NatTravPortForwardingRule, 0, NULL},
		
		{"wifi_channel", &_DefaultWifiChannel, 1, "1"},
		{"remote-image-format", &_RemoteImageFormat, 1, "QQVGA"},
		{"god-mode", &_GodMode, 0, NULL},
		
		{NULL, NULL, 0, NULL}
	};
	char *Value;
	int i, Success = 0;
	
	
	TRACE();
	
#ifndef EMBEDDED
	if(NVRamInit() != NVRamSuccess)
	{
		LOG_DEBUG("error: NVRamInit()\n");
		goto _end_;
	}
#endif
	
	
	// automatic grabber
	i = 0;
	while(ConfigLoader[i].Attribute)
	{
		*ConfigLoader[i].Value = NULL;
		
		Value = NVRamGet(ConfigLoader[i].Attribute);
		if(!Value)
		{
			if(ConfigLoader[i].Required)
			{
				if(ConfigLoader[i].DefaultValue)
				{
					*ConfigLoader[i].Value = strdup(ConfigLoader[i].DefaultValue);
				}
				else
				{
					LOG_DEBUG("error: missing attribute '%s'\n", ConfigLoader[i].Attribute);
					return 0;
				}
			}
			else
			{
				LOG_DEBUG("warning: missing attribute '%s'\n", ConfigLoader[i].Attribute);
			}
		}
		else
		{
			*ConfigLoader[i].Value = Value;
		}
		
		i++;
	}
	
	
	UseRemoteQVGA = 0;
	if(strcmp(_RemoteImageFormat, "QVGA") == 0)
		UseRemoteQVGA = 1;
	free(_RemoteImageFormat);
	_RemoteImageFormat = NULL;
	
	
	LOG_DEBUG("loading sound event 0 from file '%s'\n", SoundEvent0_File);
	if(!Sound_Load(SoundEvent0_File, &SoundEvent0_Handle))
		return 0;
	
	LOG_DEBUG("loading sound event 1 from file '%s'\n", SoundEvent1_File);
	if(!Sound_Load(SoundEvent1_File, &SoundEvent1_Handle))
		return 0;
	
	LOG_DEBUG("loading sound event 2 from file '%s'\n", SoundEvent2_File);
	if(!Sound_Load(SoundEvent2_File, &SoundEvent2_Handle))
		return 0;
	
	LOG_DEBUG("loading sound event 3 from file '%s'\n", SoundEvent3_File);
	if(!Sound_Load(SoundEvent3_File, &SoundEvent3_Handle))
		return 0;
	
	LOG_DEBUG("loading sound event 4 from file '%s'\n", SoundEvent4_File);
	if(!Sound_Load(SoundEvent4_File, &SoundEvent4_Handle))
		return 0;
	
	LOG_DEBUG("loading sound event 5 from file '%s'\n", SoundEvent5_File);
	if(!Sound_Load(SoundEvent5_File, &SoundEvent5_Handle))
		return 0;
	
	LOG_DEBUG("loading sound event 6 from file '%s'\n", _SoundEvent6_File);
	if(!Sound_Load(_SoundEvent6_File, &SoundEvent6_Handle))
		LOG_DEBUG("loading sound event 6 failed, will load later\n");
	
	LOG_DEBUG("loading sound event 7 from file '%s'\n", _SoundEvent7_File);
	if(!Sound_Load(_SoundEvent7_File, &SoundEvent7_Handle))
		LOG_DEBUG("loading sound event 7 failed, will load later\n");
	
	LOG_DEBUG("loading sound event snapshot from file '%s'\n", SoundEventSnapshot_File);
	if(!Sound_Load(SoundEventSnapshot_File, &SoundEventSnapshot_Handle))
		return 0;
	
	LOG_DEBUG("loading sound event record from file '%s'\n", SoundEventRecord_File);
	if(!Sound_Load(SoundEventRecord_File, &SoundEventRecord_Handle))
		return 0;
	
	LOG_DEBUG("loading sound event connected from file '%s'\n", SoundEventConnected_File);
	if(!Sound_Load(SoundEventConnected_File, &SoundEventConnected_Handle))
		return 0;
		
	VolumeFactor100 = 100;
	VolumeOffset100 = 0;
	if(StrVolumeFactor100 && StrVolumeOffset100)
	{
		VolumeFactor100 = atoi(StrVolumeFactor100);
		VolumeOffset100 = atoi(StrVolumeOffset100);
	}
	
	AllowDirectRemote = 0;
	if(StrDirectRemote)
	{
		if(StrDirectRemote[0] == '1')
			AllowDirectRemote = 1;
	}
	
	GodMode = 0;
	if(_GodMode)
	{
		if(_GodMode[0] == '1')
			GodMode = 1;
	}
	

	REPLACE_ALLOCATED_STRING(UID, _UID);
	REPLACE_ALLOCATED_STRING(RemoteUID, _RemoteUID);
	REPLACE_ALLOCATED_STRING(RemotePassword, _RemotePassword);
	REPLACE_ALLOCATED_STRING(AudioMixerDevice, _AudioMixerDevice);
	REPLACE_ALLOCATED_STRING(AudioInputDevice, _AudioInputDevice);
	REPLACE_ALLOCATED_STRING(AudioOutputDevice, _AudioOutputDevice);
	REPLACE_ALLOCATED_STRING(VideoCaptureDevice, _VideoCaptureDevice);
	REPLACE_ALLOCATED_STRING(AccountList, _AccountList);
	
	REPLACE_ALLOCATED_STRING(SoundEvent6_File, _SoundEvent6_File);
	REPLACE_ALLOCATED_STRING(SoundEvent7_File, _SoundEvent7_File);
	
	REPLACE_ALLOCATED_STRING(SSLDHFile, _SSLDHFile);
	REPLACE_ALLOCATED_STRING(SSLCipher, _SSLCipher);
	
	REPLACE_ALLOCATED_STRING(NatTravServer, _NatTravServer);
	REPLACE_ALLOCATED_STRING(NatTravTCPPorts, _NatTravTCPPorts);
	REPLACE_ALLOCATED_STRING(NatTravUDPPorts, _NatTravUDPPorts);
	REPLACE_ALLOCATED_STRING(NatTravPortForwardingRule, _NatTravPortForwardingRule);
	
	DefaultWifiChannel = atoi(_DefaultWifiChannel);
	if(DefaultWifiChannel <= 0 || DefaultWifiChannel > 11)
		DefaultWifiChannel = 1;
	
#ifdef EMBEDDED
	
	if ((Serial = cfg_static_get("serial")) == NULL) {
		Serial = strdup("pipo");
	}
	
	{
#define SOFTWARE_VERSION_FILE "/etc/firmware-version"
#define SOFTWARE_VERSION_SIZE  16
		FILE *File = NULL;
		char Version[64];
		
		
		Version[0] = 0;
		File = fopen(SOFTWARE_VERSION_FILE, "r");
		if (!File)
		{
			LOG_DEBUG("error: reading firmware version\n");
			log_perror(LOG_ERR, "Couldn't read firmware version");
		}
		else
		{
			if(!fgets(Version, sizeof(Version) - 1, File))
				Version[0] = 0;
			else
				String_Trim(Version, 0);
			fclose(File);
		}
		
		if(!Version[0])
			strcpy(Version, "0.0.1");
		
		SoftwareVersion = strdup(Version);
	}
#else
	Serial = strdup("pipo");
	SoftwareVersion = strdup("0.0.1");
#endif
	
	Accounts_Reload(AccountList);
	
	Success = 1;
#ifndef EMBEDDED
_end_:
#endif
	
	// automatic free
	i = 0;
	while(ConfigLoader[i].Attribute)
	{
		if(*ConfigLoader[i].Value)
			free(*ConfigLoader[i].Value);
		
		i++;
	}
	
	LOG_DEBUG("config: AudioMixerDevice = %s\n", AudioMixerDevice);
	LOG_DEBUG("config: AudioInputDevice = %s\n", AudioInputDevice);
	LOG_DEBUG("config: AudioOutputDevice = %s\n", AudioOutputDevice);
	LOG_DEBUG("config: VideoCaptureDevice = %s\n", VideoCaptureDevice);
	
	return 1;
}

/*
	Discover functions
*/

void *hDiscoverThread = NULL;

int Discover_Callback(char *Buffer, int szBuffer)
{
	int lBuffer = 0;
	
	
	LOCK(&ConfigCS);
	
	lBuffer += snprintf(Buffer + lBuffer, szBuffer - 1 - lBuffer, "uid=%s", UID);
	if(ConnectedUser)
		lBuffer += snprintf(Buffer + lBuffer, szBuffer - 1 - lBuffer, ",connected-user=%s", ConnectedUser);
	
	UNLOCK(&ConfigCS);
	
	return lBuffer;
}


int Discover_Thread(void *hThread, void *Data)
{
	// fixme: no infinite loop
	Discover_Server(PROTO_PORT_DISCOVER, Discover_Callback);
	return 0;
}


void Discover_Start(void)
{
	hDiscoverThread = Thread_Master_Open(Discover_Thread, NULL);
}


void Discover_Stop(void)
{
	Thread_Master_SetCloseEvent(hDiscoverThread);
	Thread_Master_WaitThreadTermination(hDiscoverThread, 10, 1);
	Thread_Master_Close(hDiscoverThread);
	hDiscoverThread = NULL;
}

/*
	Video functions
*/

int Video_Thread_Device(void *hThread, void *Data)
{
#ifndef EMBEDDED
	TVideoDevice *VideoDevice = NULL;
	BYTE b0, b1, *Frame;
#endif
	struct timeval tv_before, tv_before_lock;
	struct timeval tv_after;
	int t_spent;
	
	TRACE();
	
	
	
	Event_JPEGFrame = 0;
	
#ifdef USE_STATS
	TBitrateEstimator *BEVideoCaptured = BitrateEstimator_Open();
	TBitrateEstimator *BEVideoFrameCaptured = BitrateEstimator_Open();
#endif
	
#ifdef EMBEDDED
	if(Connection_IsLocal())
		VideoDevice = VideoDeviceOV530_Open(VideoCaptureDevice);
	else
		VideoDevice = VideoDeviceOV530_OpenEx(VideoCaptureDevice, !UseRemoteQVGA);
#else
	VideoDevice = Video_Init(VideoCaptureDevice, IMAGE_MODE_RGB24);
#endif
	if(!VideoDevice)
	{
		LOG_DEBUG("error: opening video device %s\n", VideoCaptureDevice);
		goto _end_;
	}
	LOG_DEBUG("video device %s opened\n", VideoCaptureDevice);
	
	//Led_State_Update(LED_USER_FLASH, 1);
	
	while(1)
	{
		//LOG_DEBUG("loop\n");
		gettimeofday(&tv_before, NULL);
		
		if(Thread_Slave_GetCloseEvent(hThread))
		{
			LOG_DEBUG("stopping video\n");
			break;
		}
		
#ifdef EMBEDDED
		if(!VideoDeviceOV530_GetFrame(VideoDevice, JPEGFrames[1-JPEGCurrent], &lJPEGFrames[1-JPEGCurrent]))
		{
			LOG_DEBUG("error: VideoDeviceOV530_GetFrame()\n");
			break;
		}
#else
		Frame = Video_NextFrame(VideoDevice);
		
		b0 = Frame[0];
		b1 = Frame[1];
		lJPEGFrame = ((int)b0 + 256 * (int)b1) * 8;
		pJPEGFrame = &Frame[2];
#endif
		
		if(lJPEGFrames[1-JPEGCurrent] == 0 || (JPEGFrames[1-JPEGCurrent][0] != 0xff && JPEGFrames[1-JPEGCurrent][0] != 0xD8))
		{
			LOG_DEBUG("error: not a valid jpeg file\n");
		}
		else
		{
			gettimeofday(&tv_before_lock, NULL);
			if (pthread_mutex_trylock(&EventCS) == 0) {
				JPEGCurrent = 1 - JPEGCurrent;							 
				Event_JPEGFrame = 1;
				UNLOCK(&EventCS);
				
#ifdef USE_STATS
				BitrateEstimator_Update(BEVideoCaptured, lJPEGFrames[JPEGCurrent] + PACKET_HEADER_SIZE);
				Bitrate_VideoCaptured = BEVideoCaptured->dwAvgByteRateF0;
				BitrateEstimator_Update(BEVideoFrameCaptured, 1);
				Framerate_VideoCaptured = BEVideoFrameCaptured->dwAvgByteRateF0;
#endif
				
			} else {
				LOG_DEBUG("frame: missed lock\n");
				continue;
			}
		}
		
		gettimeofday(&tv_after, NULL);
		t_spent = (int) ((tv_after.tv_usec - tv_before.tv_usec) / 1000 + (tv_after.tv_sec - tv_before.tv_sec) * 1000);
        if (t_spent <= 55) {
            usleep(55000 - t_spent * 1000);
            LOG_DEBUG("frame ok\n");
        } else {
        	int t_lock = (int) ((tv_after.tv_usec - tv_before_lock.tv_usec) / 1000 + (tv_after.tv_sec - tv_before_lock.tv_sec) * 1000);
            LOG_DEBUG("frame is late : (%d)/(%d)\n", t_lock, t_spent);
        }
		
		// slow down frame rate for remote connection
		if(!Connection_IsLocal())
			Time_Sleep(35);
	}
	
_end_:
#ifdef USE_STATS
	BitrateEstimator_Close(BEVideoCaptured);
	BitrateEstimator_Close(BEVideoFrameCaptured);
#endif
	
	if(VideoDevice)
	{
#ifdef EMBEDDED
		VideoDeviceOV530_Close(VideoDevice);
#else
		Video_Close(VideoDevice);
#endif
		VideoDevice = NULL;
	}
	
	LOG_DEBUG("video thread terminated\n");
	
	return 0;
}


void Video_Start(void)
{
	TRACE();
	
#ifdef HAVE_VIDEO
	// fixme: do not launch thread twice
	hVideoThread = Thread_Master_Open(Video_Thread_Device, NULL);
#endif
}


void Video_Stop(void)
{
	TRACE();
	
	Thread_Master_SetCloseEvent(hVideoThread);
	Thread_Master_WaitThreadTermination(hVideoThread, 10, 1);
	Thread_Master_Close(hVideoThread);
	hVideoThread = NULL;
}

/*
	Commands functions
*/

void Command_Leds(int Led0, int Led1, int Led2)
{
	int i;
	char Buffer[256];
	
	
	// fixme: complete implementation
	
	i = snprintf(Buffer, sizeof(Buffer) - 1, "update leds state: ");
	if(Led0 != -1)
	{
		//SetLedState(0, Led0);
		i += snprintf(Buffer + i, sizeof(Buffer) - 1 - i, "led0(%d) ", Led0);
	}
	if(Led1 != -1)
	{
		//SetLedState(1, Led1);
		i += snprintf(Buffer + i, sizeof(Buffer) - 1 - i, "led1(%d) ", Led1);
	}
	if(Led2 != -1)
	{
		//SetLedState(2, Led2);
		i += snprintf(Buffer + i, sizeof(Buffer) - 1 - i, "led2(%d) ", Led2);
	}
	
	LOG_DEBUG("%s\n", Buffer);
	
	Led_State_Update(0, 0);
}


void Command_Move(int Left, int Right)
{
	LOG_DEBUG("move [%d %d]\n", Left, Right);
	
	// translate move values
	{
		int AbsLeft, AbsRight, SignLeft, SignRight;
		int NewLeft, NewRight;
		
		
		AbsLeft = 0;
		SignLeft = 0;
		if(Left > 0)
		{
			AbsLeft = Left;
			SignLeft = 1;
		}
		else if(Left < 0)
		{
			AbsLeft = -Left;
			SignLeft = -1;
		}
		
		
		AbsRight = 0;
		SignRight = 0;
		if(Right > 0)
		{
			AbsRight = Right;
			SignRight = 1;
		}
		else if(Right < 0)
		{
			AbsRight = -Right;
			SignRight = -1;
		}
		
		NewLeft = Left;
		NewRight = Right;
		
		if(AbsLeft > AbsRight + 5)
		{
			NewLeft = AbsLeft + (AbsLeft - AbsRight);
			if(NewLeft > 3 * AbsLeft / 2)
				NewLeft = 3 * AbsLeft / 2;
			if(NewLeft > 100)
				NewLeft = 100;
			NewLeft = NewLeft * SignLeft;
			
			NewRight = AbsRight - (AbsLeft - AbsRight);
			if(NewRight <= 0)
				NewRight = 1;
			NewRight = NewRight * SignRight;
		}
		
		if(AbsRight > AbsLeft + 5)
		{
			NewRight = AbsRight + (AbsRight - AbsLeft);
			if(NewRight > 3 * AbsRight / 2)
				NewRight = 3 * AbsRight / 2;
			if(NewRight > 100)
				NewRight = 100;
			NewRight = NewRight * SignRight;
			
			NewLeft = AbsLeft - (AbsRight - AbsLeft);
			if(NewLeft <= 0)
				NewLeft = 1;
			NewLeft = NewLeft * SignLeft;
		}
		
		Left = NewLeft;
		Right = NewRight;
	}
	
	LOG_DEBUG("move [%d %d] (translated)\n", Left, Right);
	
	if(EngineSocket >= 0)
	{
		TEngineMsg Msg;
		
		
		memset(&Msg, 0, sizeof(Msg));
		
		Msg.Type = MESSAGE_TYPE_MOVE;
		Msg.Value = ((Left & 0x0000ffff) << 16) | (Right & 0x0000ffff);
		
		//LOG_DEBUG("value = %08x\n", Msg.Value);
		Net_SendTo(EngineSocket, (BYTE*)&Msg, sizeof(TEngineMsg), htonl(INADDR_LOOPBACK), htons(ENGINE_READ_PORT));
	}
}


void Command_Volume(int Volume)
{
	char Buffer[256];
	
	LOG_DEBUG("setting output volume to %d%%\n", Volume);
#ifdef EMBEDDED 
	snprintf(Buffer, sizeof(Buffer) - 1, "audio_mixer set-volume -d %s -c main,pcm -v %d", AudioMixerDevice, Volume);
#else
	snprintf(Buffer, sizeof(Buffer) - 1, "./audio_mixer set-volume -d %s -c main -v %d", AudioMixerDevice, Volume);
#endif
	LOG_DEBUG("command: [%s]\n", Buffer);
	system(Buffer);
}


void MultimediaServices_Start(void)
{
	TRACE();
	
	log_msg(LOG_INFO, "Starting multimedia services");
	
	Video_Start();
	Micro_Start();
	Led_State_Update(LED_USER_FLASH, 0);
#ifdef HAVE_SOUND
	SoundEngine_Open(AudioOutputDevice, SOUND_SAMPLE_RATE, SOUND_BITS_PER_SAMPLE);
#endif
	
	Time_Sleep(250);
	SoundEngine_Sound_Play(SoundEventConnected_Handle);
}


void MultimediaServices_Stop(void)
{
	Led_State_Update(LED_USER_FLASH, 0);
	Video_Stop();
	Micro_Stop();
	Music_Stop();
	
	// fixme: bug if Speaker_Stop() is called after SoundEngine_Close()
	Speaker_Stop();
	
	log_msg(LOG_INFO, "Stopping multimedia services");
	
#ifdef HAVE_SOUND
	SoundEngine_Close();
#endif
}

/*
	Network & connection management function
*/

int Server_ReceivedFinished(int ID)
{
	switch(ID)
	{
		case FILE_ID_SOUND_EVENT_6:
		{
			Sound_Unload(&SoundEvent6_Handle);
			if(!Sound_Load(SoundEvent6_File, &SoundEvent6_Handle))
				LOG_DEBUG("loading sound event 6 failed\n");
			break;
		}
		
		case FILE_ID_SOUND_EVENT_7:
		{
			Sound_Unload(&SoundEvent7_Handle);
			if(!Sound_Load(SoundEvent7_File, &SoundEvent7_Handle))
				LOG_DEBUG("loading sound event 7 failed\n");
			break;
		}
		
		case FILE_ID_CONFIG:
		{
			// fixme: update config and reboot
			break;
		}
		
		case FILE_ID_FIRMWARE:
		{
			// fixme: flash and reboot
			LOG_DEBUG("flash and reboot\n");
#ifdef EMBEDDED
			/* stop watchdog */
			system("killall cerberus");
			execlp("/etc/rc.d/upgrade.sh", "upgrade.sh", NULL);
			/* ... exec failed */
			LOG_DEBUG("exec failed\n");
#endif
			Led_State_Update(0, 0);
			exit(0);
			break;
		}
		
		default:
		{
			LOG_DEBUG("nothing to do with file id %d for now\n", ID);
			return 0;
		}
	}
	
	return 1;
}


int Server_Msg_File()
{
	BYTE Flag;
	int ID, szToWrite;
	
	
	// format: <id:byte><flag:byte><data:*>
	ID = NetBuffer[0];
	Flag = NetBuffer[1];
	
	if(Flag & SENDFILE_FLAG_BEGIN)
	{
		char *Filename = NULL;
		
		if(RecvFile)
		{
			LOG_DEBUG("warning: already receiving file\n");
			fclose(RecvFile);
			RecvFile = NULL;
		}
		
		switch(ID)
		{
			case FILE_ID_SOUND_EVENT_6:
			{
				Filename = SoundEvent6_File;
				break;
			}
			
			case FILE_ID_SOUND_EVENT_7:
			{
				Filename = SoundEvent7_File;
				break;
			}
			
			case FILE_ID_MUSIC:
			{
				Filename = MP3_DIR "music.mp3";
				break;
			}
			
			case FILE_ID_CONFIG:
			{
				Filename = "update.cfg";
				break;
			}
			
			case FILE_ID_FIRMWARE:
			{
				if(!Connection_HaveAdminPrivilege())
				{
					LOG_DEBUG("warning: no administrative privilege\n");
					return 1;
				}
				
				Filename = "/tmp/firmware.bin";
				break;
			}
		}
		
		if(!Filename)
		{
			LOG_DEBUG("error: invalid file id %d\n", ID);
			return 0;
		}
		
		LOG_DEBUG("writing data to file '%s'\n", Filename);
		
		unlink(Filename);
		RecvFile = fopen(Filename, "wb");
		if(!RecvFile)
		{
			LOG_DEBUG("error: opening file '%s'\n", Filename);
			// fixme: send error
			return 1;
		}
	}
	
	if(!RecvFile)
	{
		LOG_DEBUG("warning: no file opened\n");
		return 1;
	}
	
#ifdef USE_STATS
	BitrateEstimator_Update(BEOtherReceived, lNetBuffer + PACKET_HEADER_SIZE);
	Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
	
	szToWrite = lNetBuffer - 2;
	if(szToWrite)
		fwrite(NetBuffer + 2, 1, lNetBuffer - 2, RecvFile);
	
	if(Flag & SENDFILE_FLAG_END)
	{
		fclose(RecvFile);
		RecvFile = NULL;
		
		Server_ReceivedFinished(ID);
	}
	
	return 1;
}


int Server_Authenticate(char *Login, char *Password)
{
	TAccount *pAccount;
	
	pAccount = Accounts_FindByLogin(Login);
	if(!pAccount)
	{
		LOG_DEBUG("error: account not found\n");
		return 0;
	}
	if(strcmp(pAccount->Password, Password) != 0)
	{
		LOG_DEBUG("error: invalid password\n");
		return 0;
	}
	
	LOG_DEBUG("authentication successful of '%s'\n", Login);
	
	return 1;
}


int Server_Msg_Log(void)
{
	char *Buffer = NULL, **Lines = NULL, *Line;
	int i, szBuffer, lBuffer, lLines, Offset, Result = 1;
	
	
	szBuffer = FileSystem_FileSize("/tmp/log");
	if(szBuffer <= 0)
	{
		LOG_DEBUG("error: FileSystem_FileSize()\n");
		goto _end_;
	}
	
	szBuffer *= 2;
	Buffer = malloc(szBuffer);
	lBuffer = szBuffer;
	
	if(!FileSystem_FileToBuffer("/tmp/log", Buffer, &lBuffer))
	{
		LOG_DEBUG("error: FileSystem_FileToBuffer()\n");
		goto _end_;
	}
	Buffer[lBuffer] = 0;
	
	//LOG_DEBUG("logs:\n%s\n", Buffer);
	
	// limit to 8kB of logs
	Offset = 0;
	if(lBuffer > 8*1024)
	{
		int iPos;
		
		iPos = String_IndexOf(Buffer + lBuffer - 8*1024, '\n');
		if(iPos < 0)
			goto _end_;
		
		Offset = iPos + lBuffer - 8*1024 + 1;
	}
	
	Lines = String_Split(Buffer + Offset, '\n', &lLines);
	if(!Lines)
	{
		LOG_DEBUG("error: String_Split()\n");
		goto _end_;
	}
	
	free(Buffer);
	Buffer = NULL;
	
	lNetBuffer = 0;
	lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "time\t%d\n", (int)time(NULL));
	for(i=0;i<lLines;i++)
	{
		Line = Lines[i];
		
		if(!Line)
			continue;
		
		if(String_Trim(Line, 0) <= 0)
			continue;
		
		lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "log\t%s\n", Line);
	}
	
	LOG_DEBUG("sending back logs:\n%s\n", NetBuffer);
	
	if(!Connection_Write(PACKET_TYPE_LOG, NetBuffer, lNetBuffer))
	{
		LOG_DEBUG("error: Connection_Write()\n");
		Result = 0;
		goto _end_;
	}
	
#ifdef USE_STATS
	BitrateEstimator_Update(BEOtherSent, lNetBuffer + PACKET_HEADER_SIZE);
	Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
	
_end_:
	if(Buffer)
		free(Buffer);
	
	if(Lines)
		String_DestroySplitArray(Lines);
	
	return Result;
}

int Server_Msg_Config(void)
{
	if(lNetBuffer == 0)
	{
		// empty request, send back full configuration list
		char *WirelessFav = NVRamGet("wireless-fav");
		char *DirectRemote = NVRamGet("direct-remote");
		char *RemoteImgFormat = NVRamGet("remote-image-format");
		
		// append accounts
		lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "accounts=%s", AccountList);
		
		if(WirelessFav)
		{
			lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "&wireless-fav=%s", WirelessFav);
			free(WirelessFav);
		}
		
		if(DirectRemote)
		{
			lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "&direct-remote=%s", DirectRemote);
			free(DirectRemote);
		}
		
		if(RemoteImgFormat)
		{
			lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "&remote-image-format=%s", RemoteImgFormat);
			free(RemoteImgFormat);
		}
		
		if(NatTravPortForwardingRule && NatTravPortForwardingRule[0])
			lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "&port-forwarding=%s", NatTravPortForwardingRule);
		
		lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "&uid=%s&remote-uid=%s&remote-password=%s&software-version=%s&serial=%s&default-wifi-channel=%d", UID, RemoteUID, RemotePassword, SoftwareVersion, Serial, DefaultWifiChannel);
		
		{
			TInterfaceInfo *IPInfo;
			int i, lIPInfo;
			char *WirelessInterface = NULL;
			char IP[20], Netmask[20], MAC[20];
			
			IP[0] = 0;
			Netmask[0] = 0;
			MAC[0] = 0;
			
			WirelessInterface = NVRamGet("wifi_if");
			if(WirelessInterface)
			{
				if(IP_GetInterfaceTable(&IPInfo, &lIPInfo))
				{
					for(i=0;i<lIPInfo;i++)
					{
						if(strcmp(IPInfo[i].Name, WirelessInterface) == 0)
						{
							Net_DwordToIP(IPInfo[i].dwIP, IP);
							Net_DwordToIP(IPInfo[i].dwNetmask, Netmask);
							IP_MACToString(IPInfo[i].bMAC, MAC);
							break;
						}
					}
					IP_FreeInterfaceTable(IPInfo, lIPInfo);
				}
				free(WirelessInterface);
			}
			
			lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "&ip=%s/%s&mac=%s", IP, Netmask, MAC);
		}
		
		
		LOG_DEBUG("sending back full config: [%s]\n", NetBuffer);
		
		if(!Connection_Write(PACKET_TYPE_CONFIG, NetBuffer, lNetBuffer))
		{
			LOG_DEBUG("error: Connection_Write()\n");
			return 0;
		}
		
#ifdef USE_STATS
		BitrateEstimator_Update(BEOtherSent, lNetBuffer + PACKET_HEADER_SIZE);
		Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
	}
	else
	{
		// update accounts, then disconnect user, if not valid anymore
		char **Array, *CfgToken;
		int lArray, DoDisconnect, NVRamUpdated;
		
		NetBuffer[lNetBuffer] = 0;
		
		//strcpy(NetBuffer, "direct-remote=0&uid=Spykee&remote-password=&port-forwarding=&accounts=admin:admin;clac:dimebag");
		
		DoDisconnect = 0;
		NVRamUpdated = 0;
		//RestartRemoteListener = 0;
		
		LOG_DEBUG("updating config: [%s]\n", NetBuffer);
		
		Array = String_Split((char*)NetBuffer, '&', &lArray);
		if(Array)
		{
			int i;
			char *Value;
			
			for(i=0;i<lArray;i++)
			{
				CfgToken = Array[i];
				Value = NULL;
				
				if(String_StartsWithEx(CfgToken, "accounts=", &Value))
				{
					// update our string
					LOG_DEBUG("updating accounts: [%s]\n", Value);
					
					// check that admin account is not broken
					TAccount *AdminAcct = Accounts_FindByLogin(ADMIN_ACCOUNT);
					char *ValueDup, **AcctArray, *AdminPasswd;
					int j, lAcctArray;
					
					
					AdminPasswd = NULL;
					ValueDup = strdup(Value);
					AcctArray = String_Split(ValueDup, ';', &lAcctArray);
					for(j=0;j<lAcctArray;j++)
					{
						if(String_StartsWithEx(AcctArray[j], ADMIN_ACCOUNT ":", &AdminPasswd))
							break;
					}
					
					if(!AdminPasswd || strlen(AdminPasswd) < 1)
					{
						int lValueDup, szValueDup;
						
						LOG_DEBUG("warning: tried to delete admin account\n");
						
						// tried to delete admin account, or password is empty, add it again
						free(ValueDup);
						szValueDup = strlen(Value) + 1 + strlen(ADMIN_ACCOUNT) + 1 + strlen(AdminAcct->Password) + 1 + 32;	// 32: just for padding
						ValueDup = malloc(szValueDup);
						lValueDup = snprintf(ValueDup, szValueDup - 1, "%s", Value);
						if(lValueDup)
							lValueDup += snprintf(ValueDup + lValueDup, szValueDup - lValueDup - 1, ";%s:%s", ADMIN_ACCOUNT, AdminAcct->Password);
						else
							lValueDup += snprintf(ValueDup + lValueDup, szValueDup - lValueDup - 1, "%s:%s", ADMIN_ACCOUNT, AdminAcct->Password);
						Value = ValueDup;
					}
					
					REPLACE_ALLOCATED_STRING(AccountList, Value);
					
					NVRamSet("accounts", AccountList);
					NVRamUpdated++;
					
					// update account structure
					Accounts_Reload(AccountList);
					
					if(!Accounts_FindByLogin(ConnectedUser))
					{
						// account was deleted
						LOG_DEBUG("currently connected account %s was deleted, disconnecting user\n", ConnectedUser);
						DoDisconnect = 1;
					}
					
					free(ValueDup);
					String_DestroySplitArray(AcctArray);
				}
				else if(String_StartsWithEx(CfgToken, "wireless-fav=", &Value))
				{
					LOG_DEBUG("updating wireless-fav: [%s]\n", Value);
					NVRamSet("wireless-fav", Value);
					NVRamUpdated++;
				}
				else if(String_StartsWithEx(CfgToken, "default-wifi-channel=", &Value))
				{
					char String[5];
					
					LOG_DEBUG("updating default-wifi-channel: [%s]\n", Value);
					DefaultWifiChannel = atoi(Value);
					if(DefaultWifiChannel <= 0 || DefaultWifiChannel > 11)
						DefaultWifiChannel = 1;
					
					snprintf(String, sizeof(String) - 1, "%d", DefaultWifiChannel);
					
					NVRamSet("wifi_channel", String);
					NVRamUpdated++;
				}
				else if(String_StartsWithEx(CfgToken, "direct-remote=", &Value))
				{
					LOG_DEBUG("updating direct-remote: [%s]\n", Value);
					
					if(Value[0] == '1')
					{
						NVRamSet("direct-remote", "1");
						AllowDirectRemote = 1;
					}
					else
					{
						NVRamSet("direct-remote", "0");
						AllowDirectRemote = 0;
					}
					//RestartRemoteListener = 1;
					NVRamUpdated++;
				}
				else if(String_StartsWithEx(CfgToken, "port-forwarding=", &Value))
				{
					LOG_DEBUG("updating port-forwarding: [%s]\n", Value);
					
					REPLACE_ALLOCATED_STRING(NatTravPortForwardingRule, Value);
					NVRamSet("nattrav-forward-ports", Value);
					NVRamUpdated++;
				}
				else if(String_StartsWithEx(CfgToken, "remote-image-format=", &Value))
				{
					LOG_DEBUG("updating remote-image-format: [%s]\n", Value);
					if(strcmp(Value, "QVGA") == 0)
					{
						UseRemoteQVGA = 1;
						NVRamSet("remote-image-format", "QVGA");
					}
					else
					{
						UseRemoteQVGA = 0;
						NVRamSet("remote-image-format", "QQVGA");
					}
					NVRamUpdated++;
				}
				else if(String_StartsWithEx(CfgToken, "remote-uid=", &Value))
				{
					LOG_DEBUG("updating remote-uid: [%s]\n", Value);
					
					REPLACE_ALLOCATED_STRING(RemoteUID, Value);
					NVRamSet("remote-uid", RemoteUID);
					NVRamUpdated++;
				}
				else if(String_StartsWithEx(CfgToken, "remote-password=", &Value))
				{
					LOG_DEBUG("updating remote-password: [%s]\n", Value);
					
					REPLACE_ALLOCATED_STRING(RemotePassword, Value);
					NVRamSet("remote-password", RemotePassword);
					NVRamUpdated++;
				}
				else if(String_StartsWithEx(CfgToken, "uid=", &Value))
				{
					LOG_DEBUG("updating uid: [%s]\n", Value);
					
					LOCK(&ConfigCS);
					REPLACE_ALLOCATED_STRING(UID, Value);
					UNLOCK(&ConfigCS);
					
					NVRamSet("uid", UID);
					NVRamUpdated++;
				}
				else
				{
					LOG_DEBUG("skip config parameter [%s]\n", CfgToken);
				}
			}
			
			String_DestroySplitArray(Array);
		}
		
		if(NVRamUpdated)
		{
			LOG_DEBUG("committing nvram\n");
			NVRamCommit();
		}
		
		if(DoDisconnect)
			return 0;
	}
	
	return 1;
}

#ifdef EMBEDDED
#include <wifi-scan.h>

int Server_Msg_WirelessDiscover(void)
{
	struct wifi_scan *result, *iter;
	int idx = 0;

	/* start wifi scanning */
	iter = result = wifi_get_networks();
	if (iter == NULL) {
		LOG_DEBUG("warning: no wifi networks detected\n");
		return 0;	
	}
	
	/* work around disconnected in adhoc mode */
	system("[ x\"$(cfg get wifi_mode)\" == x1 ] && wpa_cli reconfigure");	
	
	while(iter != NULL) {
		char network[64];
		int ret;
		if (iter->flags == 0) {
			ret = snprintf(network, 64, "%s::%d;", iter->ssid, iter->signal);
			if (ret >= 64) {
				LOG_DEBUG("Ignored ssid %s, too long\n", iter->ssid);
				goto next;	
			}
		} else if (iter->flags == WS_SEC_WEP) {
			ret = snprintf(network, 64, "%s:wep:%d;", iter->ssid, iter->signal);
			if (ret >= 64) {
				LOG_DEBUG("Ignored ssid %s, too long\n", iter->ssid);
				goto next;	
			}
		} else if ((iter->flags & WS_SEC_WPA_PSK) || (iter->flags & WS_SEC_WPA2_PSK)) {
			ret = snprintf(network, 64, "%s:wpa:%d;", iter->ssid, iter->signal);
			if (ret >= 64) {
				LOG_DEBUG("Ignored ssid %s, too long\n", iter->ssid);
				goto next;	
			}
		} else {
			LOG_DEBUG("Ignored ssid %s, unsupported flag %d\n", iter->ssid, iter->flags);
			goto next;
		}
		
		if ( idx+ret+1 > sizeof(NetBuffer)) {
			LOG_DEBUG("Ignored some ssids\n");
			break;
		}
		idx += sprintf(NetBuffer+idx,"%s", network);
next:
		iter = iter->next;
	}
	
	wifi_free_scan(result);


	if (idx > 0) { /* some networks were discovered */
		/* remove trailing ; */
		idx--;
		NetBuffer[idx] = 0;
			
		LOG_DEBUG("sending wireless-dsc: [%s]\n", NetBuffer);
		
		if(!Connection_Write(PACKET_TYPE_WIRELESS_NETWORKS, NetBuffer, idx))
		{
			LOG_DEBUG("error: Connection_Write()\n");
			return 0;
		}
		
#ifdef USE_STATS
		BitrateEstimator_Update(BEOtherSent, idx + PACKET_HEADER_SIZE);
		Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
	}
	
	return 1;
}

#else /* EMBEDDED */
int Server_Msg_WirelessDiscover(void)
{
	// fixme: implement this
	TConfiguration *Cfg;
	TSection *pSection;
	TAttribute *pAttribute;
	int i,j;
	
	
	lNetBuffer = 0;
	Cfg = Config_Read("wireless.discover.cfg");
	if(Cfg)
	{
		for(i=0;i<Cfg->nSections;i++)
		{
			pSection = Cfg->Sections[i];
			
			for(j=0;j<pSection->nAttributes;j++)
			{
				pAttribute = pSection->Attributes[j];
				
				if(strcmp(pAttribute->Name, "wireless") == 0)
				{
					String_Trim(pAttribute->Value, 0);
					lNetBuffer += snprintf((char*)NetBuffer + lNetBuffer, sizeof(NetBuffer) - 1 - lNetBuffer, "%s;", pAttribute->Value);
				}
			}
		}
		Config_Free(Cfg);
	}
	
	if(lNetBuffer > 0)
	{
		// skip trailing ';'
		lNetBuffer--;
		NetBuffer[lNetBuffer] = 0;
		
		LOG_DEBUG("sending wireless-dsc: [%s]\n", NetBuffer);
		
		if(!Connection_Write(PACKET_TYPE_WIRELESS_NETWORKS, NetBuffer, lNetBuffer))
		{
			LOG_DEBUG("error: Connection_Write()\n");
			return 0;
		}
		
#ifdef USE_STATS
		BitrateEstimator_Update(BEOtherSent, lNetBuffer + PACKET_HEADER_SIZE);
		Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
	}
	return 1;
}
#endif /* EMBEDDED */


/*
void Server_CatchSIGUSR1(int sig)
{
	//LOG_DEBUG("SIGUSR1\n");
}
*/

void Server_Login(char *Login)
{
	char log_buf[128];
	
	ConnectedUser = strdup(Login);
	
	snprintf(log_buf, sizeof(log_buf), "robot_log 4 %s", Login);
	system(log_buf);
	
	Led_State_Update(LED_USER_CONNECTED, 0);
	
	if(Activated)
		MultimediaServices_Start();
	
	if(BatteryOff)
		SendBatteryOff = 1;
}


void Server_Logout(void)
{
	char log_buf[128];
	
	if(ConnectedUser)
	{
		snprintf(log_buf, sizeof(log_buf), "robot_log 5 %s", ConnectedUser);
		system(log_buf);
		
		free(ConnectedUser);
		ConnectedUser = NULL;
		
		// fixme: bug ??
		//if(Activated)
		MultimediaServices_Stop();
		
		EnableVideo = 0;
		EnableAudioIn = 0;
		
		if(RecvFile)
		{
			fclose(RecvFile);
			RecvFile = NULL;
		}
		
		SendBatteryOff = 0;
	}
	
	// reset state
	Command_Leds(0, 0, 0);
	Command_Move(0, 0);
	Command_Volume(DEFAULT_VOLUME);
	MoveFilter_Reset();
	
	LastBatteryLevelSendTime = 0;
	
	Mute = 0;
	IsRecording = 0;
	
	Led_State_Update(LED_USER_DISCONNECTED, 0);
	/* stop autoparking */
	{
		TEngineMsg Msg;
		
		memset(&Msg, 0, sizeof(Msg));
		
		Msg.Type = MESSAGE_TYPE_BASE_FIND_CANCEL;
		Msg.Value = 0;
		
		Net_SendTo(EngineSocket, (BYTE*)&Msg, sizeof(TEngineMsg), htonl(INADDR_LOOPBACK), htons(ENGINE_READ_PORT));
	}
	
	LOG_DEBUG("user logout done\n");
}

int Reset_Video(void *hThread, void *Data) {
	/* wait for audio to stop as well */
	log_msg(LOG_NOTICE, "stopping micro");
	Micro_Stop();
	log_msg(LOG_NOTICE, "stopping video");
	Video_Stop();
	
	sleep(25);
	log_msg(LOG_NOTICE, "rmmod");
	system("rmmod ov530");
	usleep(10000);
	do {
		log_msg(LOG_NOTICE, "unbind");
		system("echo -n ehci-mv88w8xx8.1436 >/sys/bus/platform/drivers/ehci-mv88w8xx8/unbind");
		usleep(10000);
		log_msg(LOG_NOTICE, "reset");
		system("set_reg 0x80000184 0xc001004");
		usleep(10000);
		log_msg(LOG_NOTICE, "bind");
		system("echo -n ehci-mv88w8xx8.1436 >/sys/bus/platform/drivers/ehci-mv88w8xx8/bind");
		sleep(3);
	} while (!camera_ok());
	log_msg(LOG_NOTICE, "modprobe");
	system("modprobe ov530 led=0");
	usleep(10000);
	Video_Start();
	Micro_Start();
	
	return 0;
}

int Server_Loop(void)
{
	int Success = 0;
	int Now = NOW();
	
	
	if(SendBatteryOff)
	{
		uint8 Byte = MESSAGE_TYPE_BATTERY_OFF;
		Connection_Write(PACKET_TYPE_ENGINE, &Byte, 1);
		
#ifdef USE_STATS
		BitrateEstimator_Update(BEOtherSent, 1 + PACKET_HEADER_SIZE);
		Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
		SendBatteryOff = 0;
	}
	
	// send battery level
	if(Now - LastBatteryLevelSendTime > POWER_UPDATE_DELAY)
	{
		BYTE Byte;
		
		LastBatteryLevelSendTime = Now;
		
		LOG_DEBUG("robot: sending power level (%d)\n", BatteryLevel);
		
		Byte = (BYTE)BatteryLevel;
		
		// fake: simulate an unexpected behaviour: battery is always at minimum value
		//if(BatteryLevel > 0)
		//	Byte = 1;
		
		if(!Connection_Write(PACKET_TYPE_POWER, &Byte, 1))
			goto _end_;
		
#ifdef USE_STATS
		BitrateEstimator_Update(BEOtherSent, 1 + PACKET_HEADER_SIZE);
		Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
	}
	
	// smooth move
	{
		int Left, Right;
		
		if(MoveFilter_GetSmoothedValues(&Left, &Right))
			Command_Move(Left, Right);
	}
	
	// we do not have to handle events if there is no connection socket
	LOCK(&EventCS);
	
#ifdef HAVE_VIDEO
	if(Event_JPEGFrame && EnableVideo)
	{
		//LOG_DEBUG("Event_JPEGFrame\n");
		Event_JPEGFrame = 0;	// release event flag
		if(!Connection_Write(PACKET_TYPE_VIDEO, JPEGFrames[JPEGCurrent], lJPEGFrames[JPEGCurrent]))
		{
			UNLOCK(&EventCS);
			goto _end_;
		}
		
#ifdef USE_STATS
		BitrateEstimator_Update(BEVideoSent, lJPEGFrames[JPEGCurrent] + PACKET_HEADER_SIZE);
		Bitrate_VideoSent = BEVideoSent->dwAvgByteRateF0;
		BitrateEstimator_Update(BEVideoFrameSent, 1);
		Framerate_VideoSent = BEVideoFrameSent->dwAvgByteRateF0;
#endif
	}
#endif
	
	if(Event_MusicClosed)
	{
		LOG_DEBUG("Event_MusicClosed\n");
		Event_MusicClosed = 0;	// release event flag
		
		if(!Connection_Write(PACKET_TYPE_STOP, NULL, 0))
		{
			UNLOCK(&EventCS);
			goto _end_;
		}
		
#ifdef USE_STATS
		BitrateEstimator_Update(BEOtherSent, 0 + PACKET_HEADER_SIZE);
		Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
	}
	
	LOCK(&AudioInCS);
	if(Event_AudioIn && EnableAudioIn)
	{
		//LOG_DEBUG("Event_AudioIn\n");
		int szData = lAudioInBuffer;
		
		lAudioInBuffer = 0;		// reset buffer
		Event_AudioIn = 0;		// release event flag
		
		if(!Connection_Write(PACKET_TYPE_AUDIO, AudioInBuffer, szData))
		{
			UNLOCK(&EventCS);
			UNLOCK(&AudioInCS);
			goto _end_;
		}
		
#ifdef USE_STATS
		BitrateEstimator_Update(BESoundSent, szData + PACKET_HEADER_SIZE);
		Bitrate_SoundSent = BESoundSent->dwAvgByteRateF0;
#endif
	}
	UNLOCK(&AudioInCS);
	
	UNLOCK(&EventCS);
	
	/* check whether the video or audio threads are still running */
	if (!hResetVideoThread && ((hVideoThread && !((TThread *) hVideoThread)->IsRunning) || (AudioIn && AudioIn->hThread && !((TThread *) AudioIn->hThread)->IsRunning))) {
		log_msg(LOG_NOTICE, "Video or audio thread has stopped, restarting");
		/* start the reset */
		hResetVideoThread = Thread_Master_Open(Reset_Video, NULL);
	}
	
	if (hResetVideoThread && !((TThread *) hResetVideoThread)->IsRunning) {
		log_msg(LOG_NOTICE, "Video reset done");
		Thread_Master_Close(hResetVideoThread);
		hResetVideoThread = NULL;
	}
	
	Success = 1;
	
_end_:
	
	return Success;
}


int Server_HandleEngineMsg(void)
{
	TEngineMsg Msg;
	int szRead;
	BYTE Byte;
	uint32_t from_addr;
	uint16_t from_len;
	
	
	szRead = Net_RecvFrom(EngineSocket, (BYTE*)&Msg, sizeof(TEngineMsg), &from_addr, &from_len);
	if(szRead < 0)
	{
		LOG_DEBUG("error: Net_RecvFrom()\n");
		return 0;
	}
	
	if(szRead != sizeof(TEngineMsg))
	{
		LOG_DEBUG("warning: truncated read (%d/%d)\n", szRead, sizeof(TEngineMsg));
		return 1;
	}
	
	switch(Msg.Type)
	{
		case MESSAGE_TYPE_WATCHDOG:
		{
			TEngineMsg pong;
			pong.Type = MESSAGE_TYPE_WATCHDOG;
			LOG_DEBUG("watchdog ping");
			Net_SendTo(EngineSocket, (void *)&pong, sizeof(TEngineMsg), from_addr, from_len);	
			break;
		}
		
		case MESSAGE_TYPE_ACTIVATE:
		{
			LOG_DEBUG("engine message: ACTIVATE\n");
			if(Activated)
			{
				LOG_DEBUG("warning: already in activate state\n");
			}
			else
			{
				if(ConnectedUser)
				{
					MultimediaServices_Start();
					
					Byte = Msg.Type;
					Connection_Write(PACKET_TYPE_ENGINE, &Byte, 1);
					
#ifdef USE_STATS
					BitrateEstimator_Update(BEOtherSent, 1 + PACKET_HEADER_SIZE);
					Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
				}
			}
			Activated = 1;
			break;
		}
		
		case MESSAGE_TYPE_BATTERY_OFF:
		{
			LOG_DEBUG("engine message: BATTERY_OFF\n");
			if (GodMode)
				break;
			BatteryOff = 1;
			if(ConnectedUser)
			{
				Byte = Msg.Type;
				Connection_Write(PACKET_TYPE_ENGINE, &Byte, 1);
				
#ifdef USE_STATS
				BitrateEstimator_Update(BEOtherSent, 1 + PACKET_HEADER_SIZE);
				Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
			}
			break;
		}
		
		case MESSAGE_TYPE_DEACTIVATE:
		{
			LOG_DEBUG("engine message: DEACTIVATE\n");
			if (GodMode)
				break;
			if(!Activated)
			{
				LOG_DEBUG("warning: already in deactivate state\n");
			}
			else
			{
				if(ConnectedUser)
				{
					MultimediaServices_Stop();
					
					Byte = Msg.Type;
					Connection_Write(PACKET_TYPE_ENGINE, &Byte, 1);
					
#ifdef USE_STATS
					BitrateEstimator_Update(BEOtherSent, 1 + PACKET_HEADER_SIZE);
					Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
				}
			}
			Activated = 0;
			// send back message
			Net_SendTo(EngineSocket, (BYTE*)&Msg, sizeof(TEngineMsg), htonl(INADDR_LOOPBACK), htons(ENGINE_READ_PORT));
			break;
		}
		
		case MESSAGE_TYPE_BATTERY_CHARGED:
		{
			LOG_DEBUG("engine message: BATTERY_CHARGED\n");
			
			if(ConnectedUser)
			{
				Byte = Msg.Type;
				Connection_Write(PACKET_TYPE_ENGINE, &Byte, 1);
#ifdef USE_STATS
				BitrateEstimator_Update(BEOtherSent, 1 + PACKET_HEADER_SIZE);
				Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
			}
			Charging = 0;
			break;
		}
		
		case MESSAGE_TYPE_BATTERY_LEVEL:
		{
			LOG_DEBUG("engine message: BATTERY_LEVEL (%d)\n", Msg.Value);
			// we will send battery level later
			BatteryLevel = Msg.Value;
			break;
		}
		
		case MESSAGE_TYPE_BASE_NOT_FOUND:
		{
			LOG_DEBUG("engine message: BASE_NOT_FOUND\n");
			
			if(ConnectedUser)
			{
				Byte = Msg.Type;
				Connection_Write(PACKET_TYPE_ENGINE, &Byte, 1);
#ifdef USE_STATS
				BitrateEstimator_Update(BEOtherSent, 1 + PACKET_HEADER_SIZE);
				Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
			}
			break;
		}
		
		case MESSAGE_TYPE_CHARGE_ON:
		{
			LOG_DEBUG("engine message: CHARGE_ON\n");
			if(Charging)
			{
				LOG_DEBUG("warning: Charging was already set to 1\n");
				break;
			}
			
			if(BatteryLevel > 0)
				BatteryLevel = -BatteryLevel;
			Charging = 1;
			
			if(ConnectedUser)
			{
				Byte = (BYTE)BatteryLevel;
				Connection_Write(PACKET_TYPE_POWER, &Byte, 1);
#ifdef USE_STATS
				BitrateEstimator_Update(BEOtherSent, 1 + PACKET_HEADER_SIZE);
				Bitrate_OtherSent = BEOtherSent->dwAvgByteRateF0;
#endif
			}
			break;
		}
		
		case MESSAGE_TYPE_CHARGE_OFF:
		{
			LOG_DEBUG("engine message: CHARGE_OFF\n");
			if(!Charging)
			{
				LOG_DEBUG("warning: Charging was already set to 0\n");
				break;
			}
			
			if(BatteryLevel < 0)
				BatteryLevel = -BatteryLevel;
			Charging = 0;
			// we will send battery level later
			break;
		}
		case MESSAGE_TYPE_PLAY_SOUND:
		{
			LOG_DEBUG("MESSAGE_TYPE_PLAY_SOUND (%u)\n", Msg.Value);
			Play_Sound_ID(Msg.Value);
			break;
		}
		default:
		{
			LOG_DEBUG("Error: unhandled engine message '%d'\n", Msg.Type);
			break;
		}
	}
	
	return 1;
}

int Play_Sound_ID(int ID) {
	switch(ID)
		{
			case FILE_ID_SOUND_EVENT_0:
			{
				if(!Mute)
					SoundEngine_Sound_Play(SoundEvent0_Handle);
				Led_State_Update(LED_USER_JINGLE_0, 0);
				break;
			}
			case FILE_ID_SOUND_EVENT_1:
			{
				if(!Mute)
					SoundEngine_Sound_Play(SoundEvent1_Handle);
				Led_State_Update(LED_USER_JINGLE_1, 0);
				break;
			}
			case FILE_ID_SOUND_EVENT_2:
			{
				if(!Mute)
					SoundEngine_Sound_Play(SoundEvent2_Handle);
				Led_State_Update(LED_USER_JINGLE_2, 0);
				break;
			}
			case FILE_ID_SOUND_EVENT_3:
			{
				if(!Mute)
					SoundEngine_Sound_Play(SoundEvent3_Handle);
				Led_State_Update(LED_USER_JINGLE_3, 0);
				break;
			}
			case FILE_ID_SOUND_EVENT_4:
			{
				if(!Mute)
					SoundEngine_Sound_Play(SoundEvent4_Handle);
				Led_State_Update(LED_USER_JINGLE_4, 0);
				break;
			}
			case FILE_ID_SOUND_EVENT_5:
			{
				if(!Mute)
					SoundEngine_Sound_Play(SoundEvent5_Handle);
				Led_State_Update(LED_USER_JINGLE_5, 0);
				break;
			}
			case FILE_ID_SOUND_EVENT_6:
			{
				if(!Mute && SoundEvent6_Handle)
					SoundEngine_Sound_Play(SoundEvent6_Handle);
				break;
			}
			case FILE_ID_SOUND_EVENT_7:
			{
				if(!Mute && SoundEvent7_Handle)
					SoundEngine_Sound_Play(SoundEvent7_Handle);
				break;
			}
			case FILE_ID_SOUND_EVENT_SNAPSHOT:
			{
				SoundEngine_Sound_Play(SoundEventSnapshot_Handle);
				Led_State_Update(0, 0);
				break;
			}
			case FILE_ID_SOUND_EVENT_RECORD:
			{
				SoundEngine_Sound_Play(SoundEventRecord_Handle);
				IsRecording = 1 - IsRecording;
				if(IsRecording)
					Led_State_Update(0, 0);
				else
					Led_State_Update(0, 0);
				break;
			}
			case FILE_ID_SOUND_EVENT_BIPBIP:
			{
				SoundEngine_Sound_Play_Repeat(SoundEventRecord_Handle, 2);
				break;
			}
			case FILE_ID_SOUND_EVENT_BIPBIPBIP:
			{
				SoundEngine_Sound_Play_Repeat(SoundEventRecord_Handle, 3);
				break;
			}
			case FILE_ID_SOUND_EVENT_BIPBIPBIPBIP:
			{
				SoundEngine_Sound_Play_Repeat(SoundEventRecord_Handle, 4);
				break;
			}
			case FILE_ID_MUSIC:
			{
				Music_Play(MP3_DIR "music.mp3");
			break;
			}
			default:
			{
				LOG_DEBUG("error: invalid sound id %d\n", ID);
				break;
			}
	}
	return 1;
}


int Server_HandleCoreMsg(void)
{
	BYTE Type;
	
	
	//TRACE();
	
	lNetBuffer = sizeof(NetBuffer);
	if(!Connection_Read(&Type, NetBuffer, &lNetBuffer))
	{
		LOG_DEBUG("error: Connection_Read()\n");
		return 0;
	}
	
	// fixme: check lNetBuffer for each packet type
	switch(Type)
	{
		case PACKET_TYPE_STREAMCTL:
		{
			int StreamID, Enable;
			
			StreamID = NetBuffer[0];
			Enable = NetBuffer[1];
			
			LOG_DEBUG("received streamctl packet [%d,%d]\n", StreamID, Enable);
			
			switch(StreamID)
			{
				case STREAM_ID_VIDEO:
					EnableVideo = (Enable != 0);
					break;
				
				case STREAM_ID_AUDIO_IN:
					EnableAudioIn = (Enable != 0);
					break;
				
				case STREAM_ID_AUDIO_OUT:
					if(Enable)
						Speaker_Start();
					else
						Speaker_Stop();
					break;
				
				default:
					LOG_DEBUG("unhandled streamid %d\n", StreamID);
					break;
			}
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 2 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			break;
		}
		
		case PACKET_TYPE_AUDIO:
		{
			LOG_DEBUG("received audio packet\n");
			
#ifdef USE_STATS
			BitrateEstimator_Update(BESoundReceived, lNetBuffer + PACKET_HEADER_SIZE);
			Bitrate_SoundReceived = BESoundReceived->dwAvgByteRateF0;
#endif
			
			if(!Connection_IsLocal())
			{
				// direct remote: use mulaw
				lNetBuffer = AudioCompressor_DecompressFrame(NetBuffer, lNetBuffer, NetBuffer, sizeof(NetBuffer));
				if(lNetBuffer <= 0)
					break;
			}
			
			Speaker_Write(NetBuffer, lNetBuffer);
			break;
		}
		
		case PACKET_TYPE_MUTE:
		{
			LOG_DEBUG("received mute packet\n");
			
			if(NetBuffer[0])
				Mute = 1;
			else
				Mute = 0;
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 1 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			break;
		}
		
		case PACKET_TYPE_LED:
		{
			int ID, State;
			
			
			LOG_DEBUG("received led packet\n");
			
			// format: <id:byte><state:byte>
			ID = NetBuffer[0];
			State = NetBuffer[1];
			
			switch(ID)
			{
				case 0:
					Led_State_Update(LED_USER_FLASH, State);
					break;
				case 1:
					Led_State_Update(LED_USER_LEFT, State);
					break;
				case 2:
					Led_State_Update(LED_USER_RIGHT, State);
					break;
			}
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 2 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			break;
		}
		
		case PACKET_TYPE_MOVE:
		{
			int Left, Right;
			
			
			LOG_DEBUG("received move packet\n");
			
			// format: <id:byte><state:byte>
			Left = NetBuffer[0];
			if(Left >= 128)
				Left -= 256;
			
			Right = NetBuffer[1];
			if(Right >= 128)
				Right -= 256;
			
			MoveFilter_Feed(Left, Right);
			Command_Move(Left, Right);
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 2 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			break;
		}
		
		case PACKET_TYPE_PLAY:
		{
			int ID;
			
			LOG_DEBUG("received play packet\n");
			
			// format: <id:byte>
			// 0 <= id <= 7		sound event <id>
			// id = 16			sound event snapshot
			// id = 17			sound event record
			// id = 32			music
			
			ID = NetBuffer[0];
			
			Play_Sound_ID(ID);
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 1 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			break;
		}
		
		case PACKET_TYPE_STOP:
		{
			LOG_DEBUG("received stop packet\n");
			Music_Stop();
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 0 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			break;
		}
		
		case PACKET_TYPE_FILE:
		{
			LOG_DEBUG("received file packet\n");
			return Server_Msg_File();
			break;
		}
		
		case PACKET_TYPE_VOLUME:
		{
			int Volume, ScaledVolume;
			
			
			LOG_DEBUG("received volume packet\n");
			
			// format: <volume:byte>
			Volume = NetBuffer[0];
			if(Volume < 0 || Volume > 100)
				break;
			
			ScaledVolume = (Volume * VolumeFactor100) / 100 + VolumeOffset100;
			if(ScaledVolume < 0)
				ScaledVolume = 0;
			if(ScaledVolume > 100)
				ScaledVolume = 100;
			
			Command_Volume(ScaledVolume);
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 1 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			break;
		}
		
		case PACKET_TYPE_CONFIG:
		{
			LOG_DEBUG("received config packet\n");
			
			if(!Connection_HaveAdminPrivilege())
			{
				LOG_DEBUG("warning: no administrative privilege\n");
				return 1;
			}
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 0 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			return Server_Msg_Config();
			break;
		}
		
		case PACKET_TYPE_LOG:
		{
			LOG_DEBUG("received log packet\n");
			
			if(!Connection_HaveAdminPrivilege())
			{
				LOG_DEBUG("warning: no administrative privilege\n");
				return 1;
			}
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 0 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			return Server_Msg_Log();
			break;
		}
		
		case PACKET_TYPE_MOTOR_SPEED:
		{
			LOG_DEBUG("received motor-speed packet\n");
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 0 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			NetBuffer[lNetBuffer] = 0;
			NVRamSet("motor-speed", NetBuffer);
			NVRamCommit();
			LOG_DEBUG("set motor-speed to '%s'\n", NetBuffer);
			
			break;
		}
		
		case PACKET_TYPE_WIRELESS_NETWORKS:
		{
			LOG_DEBUG("received wireless-dsc packet\n");
			
			if(!Connection_HaveAdminPrivilege())
			{
				LOG_DEBUG("warning: no administrative privilege\n");
				return 1;
			}
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 0 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			return Server_Msg_WirelessDiscover();
			break;
		}
		
		case PACKET_TYPE_ENGINE:
		{
			BYTE SubType;
			TEngineMsg Msg;
			
			
			SubType = NetBuffer[0];
			
#ifdef USE_STATS
			BitrateEstimator_Update(BEOtherReceived, 1 + PACKET_HEADER_SIZE);
			Bitrate_OtherReceived = BEOtherReceived->dwAvgByteRateF0;
#endif
			
			LOG_DEBUG("received engine packet [%d]\n", SubType);
			Msg.Type = MESSAGE_TYPE_NONE;
			
			switch(SubType)
			{
				case MESSAGE_TYPE_CHARGE_STOP:
				case MESSAGE_TYPE_BASE_FIND:
				case MESSAGE_TYPE_BASE_FIND_CANCEL:
				{
					Msg.Type = SubType;
					break;
				}
				default:
				{
					LOG_DEBUG("warning: unhandled type [%d]\n", SubType);
					break;
				}
			}
			
			if(Msg.Type != MESSAGE_TYPE_NONE)
				Net_SendTo(EngineSocket, (BYTE*)&Msg, sizeof(TEngineMsg), htonl(INADDR_LOOPBACK), htons(ENGINE_READ_PORT));
			
			break;
		}
		
		default:
		{
			LOG_DEBUG("invalid packet type 0x%x\n", Type);
			return 0;
		}
	}
	
	return 1;
}


void Signal_Terminate(int SignalNo)
{
	LOG_DEBUG("improper exit due to signal %d\n", SignalNo);
	DoExit = 1;
}

void Signal_Quit(int SignalNo)
{
	LOG_DEBUG("exiting due to signal %d\n", SignalNo);
	DoExit = 1;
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
	char *LogFile = NULL;
	char *LogFileNattrav = NULL;
	int Debug = 0;
	TParser_Arg ArgParser[] = {
		{"-d", "--debug", "enable debug mode", "", &Debug, ARG_TYPE_FLAG, 0},
//		{"-c", "--config", "config file", "client.cfg", &ConfigFile, ARG_TYPE_STRING, 0},
		{"-l", "--log", "log file", "", &LogFile, ARG_TYPE_STRING, 0},
		{"-L", "--log-nattrav", "log file for nattrav", "", &LogFileNattrav, ARG_TYPE_STRING, 0},
		{NULL,	NULL,	NULL, NULL, 0, 0}
	};
	int k, Result, HavePendingData;
	char AbsPath[256];
	
	
	if(!Parser_GrabArgs(ArgParser, nArgs - 1, Args + 1))
	{
		Parser_GrabArgs(ArgParser, -2, NULL);
		return -1;
	}
	
	
	{
		TLog Log;
		
		memset(&Log, 0, sizeof(TLog));
		Log.Mode = 0;
		Log.Mode |= LOG_AUTO_FLUSH;
		Log.Mode |= LOG_SHOW_FILE;
		Log.Mode |= LOG_SHOW_LINE;
		//Log.Mode |= LOG_SHOW_FUNCTION;
		Log.Mode |= LOG_SHOW_DATE;
		//Log.Mode |= LOG_SHOW_PID;
		Log.Filename = NULL;
		Log.FD = -1;
		Log.Padding = 45;
		
		if(LogFile)
		{
			Log.File = fopen(LogFile, "w");
		}
		
		if(!Log.File)
		{
			if(Debug)
				Log.File = stdout;
			else
				Log.File = fopen("/dev/null", "w");
		}
		
		Log_SetDefault(&Log);
		
		if(!Debug)
		{
			if(!BecomeDaemon())
				return 0;
		}
	}
	
	log_init(LOG_SYSLG, "robot");
	
	LOG_DEBUG("sypkee robot service, compiled on '%s'\n", __DATE__);
	{
		char AbsCmd[256];
		int lAbsCmd;
		
		LOG_DEBUG("command:     [%s]\n", Args[0]);
		
		lAbsCmd = sizeof(AbsCmd);
		if(!FileSystem_RealPath(Args[0], AbsCmd, &lAbsCmd))
			return 0;
		
		// because FileSystem_RealPath assume that a path was given as input, but it is a command
		AbsCmd[lAbsCmd - 1] = 0;
		LOG_DEBUG("abs-command: [%s]\n", AbsCmd);
		
		k = String_LastIndexOf(AbsCmd, '/');
		if(k < 0)
			return 0;
		
		memcpy(AbsPath, AbsCmd, k);
		AbsPath[k] = 0;
		LOG_DEBUG("abs-path:    [%s]\n", AbsPath);
		
		LOG_DEBUG("changing current directory to abs-path\n");
		chdir(AbsPath);
	}
	
	if(!Config_Load())
	{
		LOG_DEBUG("error: Config_Load()\n");
		return 0;
	}
	
	Net_Init();

	if (LogFileNattrav)
		Connection_Init(LogFileNattrav);
	else
		Connection_Init("/dev/null");
	Connection_SetAuthenticateCb(Server_Authenticate);
	Connection_SetLoginCb(Server_Login);
	Connection_SetLogoutCb(Server_Logout);
	Connection_SetNatTravServer(NatTravServer);
	
	InitializeCriticalSection(&EventCS);
	InitializeCriticalSection(&ConfigCS);
	
	SoundEngine_Init();
	Speaker_Init();
	Music_Init();
	MoveFilter_Reset();
	
	ConnectedUser = NULL;
	
	//signal(SIGUSR1, Server_CatchSIGUSR1);
	
	// --- open engine socket ---
	EngineSocket = Net_OpenUDPSocket();
	if(EngineSocket < 0)
	{
		LOG_DEBUG("error: Net_OpenUDPSocket\n");
		return 0;
	}
	if(!Net_BindSocket(EngineSocket, htonl(INADDR_LOOPBACK), htons(ENGINE_WRITE_PORT)))
	{
		LOG_DEBUG("error: Net_OpenUDPSocket\n");
		return 0;
	}
	// --- # ---
	
	// reset state
	Command_Leds(0, 0, 0);
	Command_Move(0, 0);
	Command_Volume(DEFAULT_VOLUME);
	
	Discover_Start();
	
	// request engine update
	{
		TEngineMsg Msg;
		
		memset(&Msg, 0, sizeof(Msg));
		
		Msg.Type = MESSAGE_TYPE_UPDATE;
		Msg.Value = 0;
		
		Net_SendTo(EngineSocket, (BYTE*)&Msg, sizeof(TEngineMsg), htonl(INADDR_LOOPBACK), htons(ENGINE_READ_PORT));
	}
	
#ifdef DEBUG
	dwLastDisplayed = Time_GetTick();
	BEVideoFrameSent = BitrateEstimator_Open();
	BEVideoSent = BitrateEstimator_Open();
	BESoundCaptured = BitrateEstimator_Open();
	BESoundSent = BitrateEstimator_Open();
	BESoundReceived = BitrateEstimator_Open();
	BEOtherReceived = BitrateEstimator_Open();
	BEOtherSent = BitrateEstimator_Open();
	StatsFile = fopen("/tmp/robot.stats", "w");
#endif
	
	Connection_Open();
	
	while(1)
	{
		if(DoExit)
		{
			LOG_DEBUG("DoExit is set\n");
			break;
		}
		
		// always add local engine udp socket
		{
			TNetSelect NetSelect;
			
			Net_Select_Reset(&NetSelect);
			Net_Select_Add(&NetSelect, EngineSocket, NET_OP_READ);
			Result = Net_Select(&NetSelect, 0);
			if(Result > 0 && Net_Select_Check(&NetSelect, EngineSocket))
			{
				if(!Server_HandleEngineMsg())
					LOG_DEBUG("warning: non fatal error on Server_HandleEngineMsg()\n");
			}
		}
		
#ifdef USE_STATS
		if(ConnectedUser)
		{
			uint32 dwNow = Time_GetTick();
			
			if(Time_GetRelativeTick(dwNow, dwLastDisplayed) >= 2000)
			{
				char TmpBuf[64];
				
				Bitrate_AllReceived = Bitrate_SoundReceived + Bitrate_OtherReceived;
				Bitrate_AllSent = Bitrate_VideoSent + Bitrate_SoundSent + Bitrate_OtherSent;
				
				if(StatsFile)
				{
					if(lStatsFile > 64)
					{
						fclose(StatsFile);
						StatsFile = fopen("/tmp/robot.stats", "w");
						lStatsFile = 0;
					}
					
					fprintf(StatsFile, "Framerate (captured):   %d fps\n", Framerate_VideoCaptured);
					fprintf(StatsFile, "Framerate (sent):       %d fps\n", Framerate_VideoSent);
					fprintf(StatsFile, "VideoCaptured:          %8s kB/s\n", ByteRateToStringKB(Bitrate_VideoCaptured, TmpBuf, sizeof(TmpBuf)));
					fprintf(StatsFile, "VideoSent:              %8s kB/s\n", ByteRateToStringKB(Bitrate_VideoSent, TmpBuf, sizeof(TmpBuf)));
					fprintf(StatsFile, "SoundCaptured:          %8s kB/s\n", ByteRateToStringKB(Bitrate_SoundCaptured, TmpBuf, sizeof(TmpBuf)));
					fprintf(StatsFile, "SoundSent:              %8s kB/s\n", ByteRateToStringKB(Bitrate_SoundSent, TmpBuf, sizeof(TmpBuf)));
					fprintf(StatsFile, "SoundReceived:          %8s kB/s\n", ByteRateToStringKB(Bitrate_SoundReceived, TmpBuf, sizeof(TmpBuf)));
					fprintf(StatsFile, "OtherReceived:          %8s kB/s\n", ByteRateToStringKB(Bitrate_OtherReceived, TmpBuf, sizeof(TmpBuf)));
					fprintf(StatsFile, "OtherSent:              %8s kB/s\n", ByteRateToStringKB(Bitrate_OtherSent, TmpBuf, sizeof(TmpBuf)));
					fprintf(StatsFile, "AllReceived:            %8s kB/s\n", ByteRateToStringKB(Bitrate_AllReceived, TmpBuf, sizeof(TmpBuf)));
					fprintf(StatsFile, "AllSent:                %8s kB/s\n", ByteRateToStringKB(Bitrate_AllSent, TmpBuf, sizeof(TmpBuf)));
					fprintf(StatsFile, "--------------------------------\n");
					fflush(StatsFile);
					
					lStatsFile++;
				}
				dwLastDisplayed = dwNow;
			}
		}
		else
		{
			dwLastDisplayed = 0;
		}
#endif
		
		HavePendingData = 0;
		Connection_HeartBeat(AllowDirectRemote, &HavePendingData);
		
		if(ConnectedUser)
		{
			// scheduled tasks & events
			if(!Server_Loop())
			{
				LOG_DEBUG("connection closed\n");
				Connection_CloseSession();
				continue;
			}
			
			// handle read from connection
			if(HavePendingData)
			{
				if(!Server_HandleCoreMsg())
				{
					// client closed connection
					LOG_DEBUG("connection closed\n");
					Connection_CloseSession();
					continue;
				}
			}
		}
		else
			SoundEngine_Try_Close();
	}
	
	Sound_Unload(&SoundEvent0_Handle);
	Sound_Unload(&SoundEvent1_Handle);
	Sound_Unload(&SoundEvent2_Handle);
	Sound_Unload(&SoundEvent3_Handle);
	Sound_Unload(&SoundEvent4_Handle);
	Sound_Unload(&SoundEvent5_Handle);
	Sound_Unload(&SoundEvent6_Handle);
	Sound_Unload(&SoundEvent7_Handle);
	Sound_Unload(&SoundEventSnapshot_Handle);
	Sound_Unload(&SoundEventRecord_Handle);
	Sound_Unload(&SoundEventConnected_Handle);
	
	LOG_DEBUG("out of main loop\n");
	
	Discover_Stop();
	
	Net_CloseSocket(&EngineSocket);
	
#ifdef USE_STATS
	BitrateEstimator_Close(BEVideoFrameSent);
	BitrateEstimator_Close(BEVideoSent);
	BitrateEstimator_Close(BESoundCaptured);
	BitrateEstimator_Close(BESoundSent);
	BitrateEstimator_Close(BESoundReceived);
	BitrateEstimator_Close(BEOtherReceived);
	BitrateEstimator_Close(BEOtherSent);
#endif
	Connection_Close();
	Connection_Cleanup();
	SoundEngine_Cleanup();
	Net_Cleanup();
	
	return 0;
}
