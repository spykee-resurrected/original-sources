/* 
 * Copyright (c)  by Ominivision
 * Copyright (c)  by Wavestorm
 * 
 * from AVIDEMO:  Ver1.1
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
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/time.h>
#include <errno.h>
#include <sys/soundcard.h>
#include <linux/videodev.h>
#include <time.h>
#include <sys/mman.h>
#include <libgen.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/ip.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <string.h>
#include <net/if.h>
#include <sys/wait.h>

#include <cfg.h>

#include "misc.h"
#include "log.h"
#include "cfg.h"
#include "Robot.h"
#include "Engine.h"
#include "Types.h"
#include "misc_robot.h"

struct ovsensor_bf {
	int autotest;
	int hz;
	int gain;
};

#define Set_Bright      _IOW('u',100,int)
#define Set_Jpegrate    _IOW('u',101,int)
#define Set_Contrast    _IOW('u',102,int)
#define Set_Saturation  _IOW('u',103,int)
#define Set_VGA         _IOW('u',104,int)
#define Set_QVGA        _IOW('u',105,int)
#define Set_SENSER_BF   _IOWR('u',106,struct ovsensor_bf)
#define Set_CIF  _IOW('u',110,int)
#define Set_QCIF  _IOW('u',111,int)
#define Set_QQVGA  _IOW('u',112,int)
#define Set_Led         _IOW('u',107,int)

int IMAGEWIDTH = 320;
int IMAGEHEIGHT = 240;

#define DEFAULT_PORT   "1234"
#define BROADCAST_PORT 1235
#define CMD_PORT 1234

#define DEFAULT_MOTOR_SPEED 110

#define SCALE 100

char *const record_args[] = {"test_audio", "record", "-d", "/dev/dsp1", "-o", "/tmp/file.raw", "-s", "16000", "-b", "16", "-l", "5000", NULL};
char *const play_args[] = {"test_audio", "play", "-d", "/dev/dsp", "-s", "16000", "-b", "16", "-i", "/tmp/file.raw", NULL};

int video_ioctl(int ifid, int picture_size, int val) {
	struct ovsensor_bf ovbf;
    
    switch (picture_size) {
    case Set_SENSER_BF:
	    if (val == -1) {
	    	ovbf.autotest=1;
	    } else if (val == 50) {
			ovbf.autotest=0;	
			ovbf.hz=50;		
			ovbf.gain=0x99;			    	
	    } else if (val == 60) {
	    	ovbf.autotest=0;	
			ovbf.hz=60;		
			ovbf.gain=0x7f;	
	    } else {
	    	printf("wrong value for bf\n");
	    }	
	    
    	if (ioctl (ifid, Set_SENSER_BF, &ovbf) == -1) {
    		printf("Set_SENSER_BF error\n");
    		return 1;
    	}
    break;
    case Set_Bright:
    	if (ioctl(ifid, Set_Bright, &val) == -1) {
            printf("Set_Bright error\n");
            return 1;
        }
        break;
    case Set_Jpegrate:
    	if (ioctl(ifid, Set_Jpegrate, &val) == -1) {
            printf("set jpegrate error\n");
            return 1;
        }
        break;
    case Set_Contrast:
    	if (ioctl(ifid, Set_Contrast, &val) == -1) {
            printf("set contrast error\n");
            return 1;
        }
        break;
    case Set_Saturation:
    	if (ioctl(ifid, Set_Saturation, &val) == -1) {
            printf("set saturation error\n");
            return 1;
        }
        break;
    case Set_VGA:
        if (ioctl(ifid, Set_VGA, &val) == -1) {
            printf("SET VGA ERROR\n");
            return 1;
        }
        IMAGEWIDTH = 640;
        IMAGEHEIGHT = 480;
        break;
    case Set_QVGA:
        if (ioctl(ifid, Set_QVGA, &val) == -1) {
            printf("SET QVGA ERROR\n");
            return 1;
        }
        IMAGEWIDTH = 320;
        IMAGEHEIGHT = 240;
        break;
    case Set_QCIF:
        if (ioctl(ifid, Set_QCIF, &val) == -1) {
            printf("SET QQVGA ERROR\n");
            return 1;
        }
        break;
       case Set_Led:
        if (ioctl(ifid, Set_Led, &val) == -1) {
            printf("Set Led error\n");
            return 1;
        }
        break;
    }
    
    return 0;
}

int launch_cmd(const char *path, char *const argv[]) {
	int pid;
	
	pid = fork();
	
	if (pid < 0) {
		log_perror(LOG_ERR, "fork");
		return pid;
	}
	
	if (pid == 0) { /* child */
		execv(path, argv);
		log_perror(LOG_ERR, "exec");
		exit(1);
	}
	
	if (pid > 0) {
		log_msg(LOG_DEBUG, "starting (%s) with pid (%d)", path, pid);
		return pid;
	}
	
	return -1;
}

int audio_init(char *device, int sample_rate, int bps, int *size) {
	int fd_dsp;
	int val, format;
	
	switch (bps) {
		case 8:
			format = AFMT_U8;
			break;
		case 16:
			format = AFMT_S16_LE;
			break;
		default:
			log_msg(LOG_ERR, "error: invalid bits per sample\n");
			return -1;
	}

	fd_dsp = open(device, O_RDONLY);
	if (fd_dsp == -1) {
		log_perror(LOG_ERR, "opening /dev/dsp");
		return -1;
	}

	set_cloexec_flag(fd_dsp, 1);

	// suspend the application until all samples have been played
	if (ioctl(fd_dsp, SNDCTL_DSP_SYNC, NULL) < 0) {
		log_perror(LOG_ERR, "ioctl(SNDCTL_DSP_SYNC):");
		close(fd_dsp);
		return -1;
	}
	
	if (ioctl(fd_dsp, SNDCTL_DSP_SETFMT, &format) < 0) {
		log_perror(LOG_ERR, "ioctl(SNDCTL_DSP_SETFMT)");
		close(fd_dsp);
		return -1;
	}

	if (ioctl(fd_dsp, SNDCTL_DSP_SAMPLESIZE, &bps) < 0) {
		log_perror(LOG_ERR, "ioctl(SNDCTL_DSP_SAMPLESIZE)");
		close(fd_dsp);
		return -1;
	}
	
	val = 0;
	if (ioctl(fd_dsp, SNDCTL_DSP_STEREO, &val) < 0) {
		log_msg(LOG_ERR, "ioctl(SNDCTL_DSP_STEREO)");
		close(fd_dsp);
		return -1;
	}
	
	if (ioctl(fd_dsp, SNDCTL_DSP_SPEED, &sample_rate) < 0) {
		log_msg(LOG_ERR, "ioctl(SNDCTL_DSP_SPEED)");
		close(fd_dsp);
		return -1;
	}
	
	if (ioctl(fd_dsp, SNDCTL_DSP_GETBLKSIZE, size) < 0) {
		log_msg(LOG_ERR, "ioctl(SNDCTL_DSP_GETBLKSIZE)");
		close(fd_dsp);
		return -1;
	}
	
	return fd_dsp;
}


int send_data(int fd, char *uid, char type, char *data, int data_len) {
	struct iovec vector[4];
	char size;
	
	size = strlen(uid) + 1;
	
	vector[0].iov_base = &type;
	vector[0].iov_len = 1;
	
	vector[1].iov_base = &size;
	vector[1].iov_len = 1;
	
	vector[2].iov_base = uid;
	vector[2].iov_len = size;
	
	vector[3].iov_base = data;
	vector[3].iov_len = data_len;
	
	return writev(fd, vector, sizeof(vector)/sizeof(struct iovec));
}


int main(int argc, char *argv[]) {
    int format = 1;
    int c;
    char *file_templ = NULL;
    char *vmbuffer = NULL;
    unsigned short *vmpointer = NULL;
    struct video_mbuf vmbuf;
    struct video_mmap vmmap;
    int fd_video, fd_output, n;
    int jpeg_size, num_img = 0;
    char *video_buf = NULL;
    int t_spent;
    struct timeval tv_beg, tv_end;
    int fd_sock = -1;
    char *port = NULL;
    char *ip_dest = NULL;
    char *uid = NULL;
	int jpeg_rate = -1;
	int bf = -1;
	int ret;
	int do_broadcast = 0;
	int fd_cmd = -1;
	int fd_connect = -1;
	int do_daemon = 1;
	int led_state = 0;
	int child_pid = -1;
	int fd_dsp = -1, audio_len;
	char *audio_buffer = NULL;
	int moving = 0;
	uint8_t motor_speed = 135;
	char *motor_speed_str;
	int reverse = 1;
	int moving_rotate = 0;
	uint8_t motor_speed_rotate = 135;
	char *motor_speed_str_rotate;
	int reverse_rotate = 1;
	int no_header = 0;

    /* get command line options */
    while ((c = getopt(argc, argv, "b:s:p:f:o:n:r:u:Bdh")) != EOF) {
        switch (c) {
        case 'd':
        	do_daemon = 0;
        	break;
        case 'B':
        	do_broadcast = 1;
        	break;
        case 'b':
            sscanf(optarg, "%d", &bf);
            break;
        case 'o':
            file_templ = optarg;
            break;
        case 'f':
            sscanf(optarg, "%d", &format);
            break;
        case 'n':
            sscanf(optarg, "%d", &num_img);
            break;
        case 'p':
        	port = optarg;
        	break;
        case 's':
        	ip_dest = optarg;
        	break;
        case 'u':
        	uid = optarg;
        case 'r':
        	sscanf(optarg, "%d", &jpeg_rate);
        	break;
        case 'h':
        	no_header = 1;
        	break;
        default:
            printf("Unknow option ignored\n");
            break;
        }
    }
    
    /* check coherence of options */
    if (ip_dest != NULL && do_broadcast == 1) {
    	fprintf(stderr, "Broadcast & destination ip are mutually exclusive\n");
    	fprintf(stderr, "Usage: %s -f [1|2|3] [-n num_img] [-o prefix] [-s ip -p port] [-u uid] [-b filter] [-B]\n", argv[0]);
    	return 0;
    }
    
    if (!do_broadcast && ip_dest == NULL && file_templ == NULL) {
    	fprintf(stderr, "Usage: %s -f [1|2|3] [-n num_img] [-o prefix] [-s ip -p port] [-u uid] [-b filter] [-B]\n", argv[0]);
    	return 0;
    }
    
    if (do_daemon) {
		if (daemon(0, 0)) {
			perror("Couldn't daemonize:");
		}
		log_init(LOG_SYSLG, "spykee_prod_test");
	} else {
		log_init(LOG_STDERR, "spykee_prod_test");
	}
	
    /* get motor speed */
    if ((motor_speed_str = cfg_static_get("motor_speed")) != NULL) {
    	int speed;
    	if (is_integer(motor_speed_str, 1, 250, &speed)) {
    		motor_speed = DEFAULT_MOTOR_SPEED;
    	} else {
    		motor_speed = 0xFF - speed;
    	}
    	free(motor_speed_str);
    }
    if ((motor_speed_str_rotate = cfg_static_get("motor_speed_rotate")) != NULL) {
    	int speed_rotate;
    	if (is_integer(motor_speed_str_rotate, 1, 250, &speed_rotate)) {
    		motor_speed = DEFAULT_MOTOR_SPEED;
    	} else {
    		motor_speed_rotate = 0xFF - speed_rotate;
    	}
    	free(motor_speed_str_rotate);
    }
    
    /* broadcast & get dest_ip */
    if (do_broadcast) { 
    	int sockfd = -1;
		struct ifreq req;
		struct sockaddr_in *sock;
		int sock_opt = 1;
		int sock_brd = -1;
		struct sockaddr_in addr;
		int ret;
		fd_set fdr;
		struct timeval tv;
		char magic[] = "magic";
		char buffer[16];
		int sock_len = sizeof(struct sockaddr_in);
		
		
		do {
			close(sockfd);
			close(sock_brd);
			
			if((sockfd = socket(PF_INET, SOCK_DGRAM, 0)) == -1) {
				perror("socket");
				exit(1);
			}
				
			/* show ip address */
			strcpy(req.ifr_name, "wlan0");
			
			/* show broadcast */
			if (ioctl(sockfd, SIOCGIFBRDADDR, &req) == -1) {
				perror("ioctl");
			}
			close(sockfd);
			
			sock = (struct sockaddr_in *) &req.ifr_broadaddr;
			sock->sin_family = AF_INET;
			sock->sin_port = htons(BROADCAST_PORT);
			
			
			if ((sock_brd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
				perror("socket");
			}
			
			setsockopt(sock_brd, SOL_SOCKET, SO_BROADCAST, &sock_opt, sizeof(int));
			
			ret = -1;
		
			if (sendto(sock_brd, magic, sizeof(magic), 0, (struct sockaddr *)sock, sizeof(struct sockaddr_in)) < 0) {
				break;
			}
			
			FD_ZERO(&fdr);
			FD_SET(sock_brd, &fdr);
			tv.tv_sec = 1;
			tv.tv_usec = 0;
			ret = select(sock_brd + 1, &fdr, NULL, NULL, &tv);
			if (ret == 0 || (ret < 0 && errno == EINTR)) {
				continue;
			} else if (ret < 0) {
				break;
			}
		
			if (FD_ISSET(sock_brd, &fdr)) {
				ret = recvfrom(sock_brd, buffer, 16, 0, (struct sockaddr *) &addr, &sock_len);
			} else {
				continue;
			}
			
			if (ret != sizeof(magic) || strncmp(magic, buffer, sizeof(magic)))
				continue;
			
			break;
		} while (1);
		
		close(sock_brd);
		
		if (ret < 0) {
			fprintf(stderr, "error while broadcasting\n");
			return -1;
		}
		
		fd_sock = socket(AF_INET, SOCK_DGRAM, 0);
		if (fd_sock == -1) {
			perror("socket:");
			return -1;
		}
		
		addr.sin_port = htons(1234);
		addr.sin_family = AF_INET;
		
		if (connect(fd_sock, (struct sockaddr *) &addr, sizeof(struct sockaddr_in)) == -1) {
			close(fd_sock);
			return -1;
		}
    }
    
    /* set up udp socket for streaming */
    if (ip_dest != NULL) {
    	struct addrinfo hints;
    	struct addrinfo *result, *rp;

    	if (port == NULL) {
    		port = DEFAULT_PORT;
    	}
    	memset(&hints, 0, sizeof(struct addrinfo));
    	hints.ai_family = AF_UNSPEC; /* ipv4 or ipv6 */
    	hints.ai_socktype = SOCK_DGRAM;
    	hints.ai_flags = 0;
    	hints.ai_protocol = 0;
    	
    	ret = getaddrinfo(ip_dest, port, &hints, &result);
    	if (ret != 0) {
    		fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(ret));
    		exit(-1);
    	}
    	
    	for(rp = result; rp != NULL; rp=rp->ai_next) {
    		fd_sock = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
    		if (fd_sock == -1) {
    			continue;
    		}
    		if (connect(fd_sock, rp->ai_addr, rp->ai_addrlen) != -1)
    			break;
    		close(fd_sock);
    	}
    	
    	if (rp == NULL) {
    		fprintf(stderr, "Could not connect\n");
    		exit(-1);
    	}
    	freeaddrinfo(result);
	}

    
    /* set up listening socket */
    fd_cmd = socket(PF_INET, SOCK_STREAM, 0);
    if (fd_cmd >= 0) {
    	struct sockaddr_in addr;
    	int opt;
    	
    	addr.sin_family = AF_INET;
    	addr.sin_addr.s_addr = INADDR_ANY;
    	addr.sin_port = htons(CMD_PORT);
    	
    	opt = 1;
        if(setsockopt(fd_cmd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        	log_perror(LOG_ERR, "setsockopt");
        }

    	if (bind(fd_cmd, (struct sockaddr *) &addr, sizeof(struct sockaddr_in)) < 0) {
    		log_perror(LOG_ERR, "bind cmd socket");
    		close(fd_cmd);
    		fd_cmd = -1;
    	} else {
    		if (listen(fd_cmd, 5) < 0) {
    			close(fd_cmd);
    			fd_cmd = -1;
    		}
    	}
    }
    
	system("audio_mixer set-volume -c all -v 90");

    /* configure video */
    fd_video = open("/dev/video0", O_RDWR);
    if (fd_video == -1) {
        printf("open of /dev/video0 failed\n");
        return 1;
    }
    set_cloexec_flag(fd_video, 1);
    
    if (format == 1) {
        video_ioctl(fd_video, Set_QVGA, 1);
    } else if (format == 2) {
        video_ioctl(fd_video, Set_VGA, 1);
    } else {
    	video_ioctl(fd_video, Set_QCIF, 1);
    }
    
    video_ioctl(fd_video, Set_SENSER_BF, bf);
    

    ioctl(fd_video, VIDIOCGMBUF, &vmbuf);
    printf("VMBUF: size=%d, frames=%d, offset[0]=%d, offset[1]=%d\n", vmbuf.size, vmbuf.frames, vmbuf.offsets[0], vmbuf.offsets[1]);

    vmbuffer = mmap(0, vmbuf.size, PROT_READ, MAP_SHARED, fd_video, 0);
    if (!(vmbuffer))
        printf("mmap failed\n");

    vmmap.format = VIDEO_PALETTE_YUV420;
    vmmap.frame = 1;
    vmmap.width = IMAGEWIDTH;
    vmmap.height = IMAGEHEIGHT;
	
    gettimeofday(&tv_beg, NULL);
    n = 0;
    do {
        char file[512];
        struct timeval tv_cap_beg, tv_cap_end;

        gettimeofday(&tv_cap_beg, NULL);

        vmmap.frame = (vmmap.frame + 1) % vmbuf.frames;

        if (ioctl(fd_video, VIDIOCMCAPTURE, &vmmap) == -1) {
            printf("VIDIOCMCAPTURE()\n");
            exit(1);
        }

        if (ioctl(fd_video, VIDIOCSYNC, &vmmap.frame) == -1) {
            printf("VIDIOCSYNC()\n");
            exit(1);
        }
        /* The length / 8 of the JPEG is stored in the first 2 bytes of vmbuffer */
        /* but this is not really the case ... */
        vmpointer = (unsigned short *) (vmbuffer + vmbuf.offsets[vmmap.frame]);
        jpeg_size = (ssize_t) ((unsigned int) (vmpointer[0]) << 3);
        video_buf = vmbuffer + vmbuf.offsets[vmmap.frame];

        // printf("vmpointer[0]=%x,vmpointer[1]=%x,vmpointer[2]=%x,vmpointer[3]=%x\n", vmpointer[0], vmpointer[1], vmpointer[2], vmpointer[3]);

        if (vmpointer[0] == 0x5453 && vmpointer[1] == 0x504f) { //driver send me "STOP" message
            printf("Driver sent stop, pas cool ...\n");
            exit(0);
        }

        if (jpeg_size > 0) {    //read a jpeg frame
            if (fd_sock) {
            	if (!no_header) {
	            	if (send_data(fd_sock, uid ? uid : "bouh", 'v', video_buf+2, jpeg_size) < 0) {
	            		log_perror(LOG_ERR, "send_data:");	
	            	}
            	} else {
            		write(fd_sock, video_buf+2, jpeg_size);
            	}
            } 
            if (file_templ) {
                snprintf(file, 512, "%s-%08d.jpg", file_templ, n);
            	fd_output = open(file, O_WRONLY | O_CREAT, 0644);
            	if (fd_output != -1) {
            	    write(fd_output, video_buf + 2, jpeg_size);
            	    close(fd_output);
            	} else {
            	    fprintf(stderr, "open of %s failed\n", file_templ);
            	}
            }
        } else {
            printf("Read video device failed!\n");
        }
        n++;
        
        fflush(stdout);
        gettimeofday(&tv_cap_end, NULL);
        t_spent = (int) ((tv_cap_end.tv_usec - tv_cap_beg.tv_usec) / 1000 + (tv_cap_end.tv_sec - tv_cap_beg.tv_sec) * 1000);
      /*  if (t_spent <= 55) {
            usleep(55000 - t_spent * 1000);
        } else {
            printf("img %d is late by %dms\n", n, t_spent - 55);
        }*/
        if (n % 1000 == 0) {
        	gettimeofday(&tv_end, NULL);
	        t_spent = (int) ((tv_end.tv_usec - tv_beg.tv_usec) / 1000 + (tv_end.tv_sec - tv_beg.tv_sec) * 1000);
	        printf("\rFPS: %f\n", 1000.0 * n / t_spent);
	        fflush(stdout);
        }
        
        if (child_pid != -1) {
        	int status;
        	pid_t ret;
        	ret = waitpid(child_pid, &status, WNOHANG);
        	
        	if (ret != 0) { /* either no children or child stopped */
        		log_msg(LOG_DEBUG, "%d has stopped", child_pid);
        		if (fd_connect) {
        			write(fd_connect, "S", 1);
        		}
        		child_pid = -1;
        	}
        }
        
        if (fd_dsp != -1) {
        	struct timeval tv;
        	fd_set fdsr;
        	tv.tv_sec = 0;
        	tv.tv_usec = 1;
        	
        	FD_ZERO(&fdsr);
        	FD_SET(fd_dsp, &fdsr);
        	ret = select(fd_dsp+1, &fdsr, NULL, NULL, &tv);
        	
        	if (ret > 0 && FD_ISSET(fd_dsp, &fdsr) && audio_buffer) {
        		ret = read(fd_dsp, audio_buffer, audio_len);
        		if (ret > 0) {
        			send_data(fd_sock, uid ? uid : "bouh", 'a', audio_buffer, ret);
        		}
        	}
        }
        
        /* was there a command on the socket or new connection ? */
        if (fd_connect != -1) {
        	struct timeval tv;
        	fd_set fdsr;
        	char c;
        	
        	tv.tv_sec = 0;
        	tv.tv_usec = 1;
        	
        	FD_ZERO(&fdsr);
        	FD_SET(fd_connect, &fdsr);
        	ret = select(fd_connect+1, &fdsr, NULL, NULL, &tv);
        	if (ret < 0 && errno == EINTR) {
        		continue;
        	}
        	if (ret < 0) {
        		close(fd_connect);
        		fd_connect = -1;
        		continue;
        	}
        	if (FD_ISSET(fd_connect, &fdsr)) {
        		ret = read(fd_connect, &c, 1);
        		if (ret < 0 && (errno == EINTR || errno == EAGAIN)) { /* fd_connect is non_blocking */
        			continue;
        		}
        		if (ret == 0) {
        			close(fd_connect);
        			fd_connect = -1;
        			led_state = 0;
        			ioctl(fd_video, Set_Led, &led_state);
        			continue;
        		}
        		switch(c) {
        		case 'l': /* switch camera led */
        			led_state = 1 - led_state;
    				ioctl(fd_video, Set_Led, &led_state);		
        			break;
        		case 'r': /* record sound */
        			if (child_pid == -1 && fd_dsp == -1) {
        				child_pid = launch_cmd("/usr/bin/test_audio", record_args);
        				if (child_pid > 0) {
        					write(fd_connect, "R", 1);
        				}
        			}
        			break;
        		case 'p': /* play recorded sound */
        			if (child_pid == -1 && fd_dsp == -1) {
        				child_pid = launch_cmd("/usr/bin/test_audio", play_args);
        				if (child_pid > 0) {
        					write(fd_connect, "P", 1);
        				}
        			}
        			break;
        		case 'm': /* send microphone input */
        			if (child_pid == -1) {
		    			if (fd_dsp == -1) {
		    				fd_dsp = audio_init("/dev/dsp1", 16000, 16, &audio_len);
		    				if (fd_dsp < 0) {
		    					log_msg(LOG_ERR, "couldn't initialize the microphone");
		    				} else {
		    					audio_buffer = (char *) malloc(audio_len);
		    					if (!audio_buffer) {
		    						close(fd_dsp);
		    						fd_dsp = -1;
		    					}
		    				}
		    			} else {
		    				log_msg(LOG_DEBUG, "stopping audio recording");
		    				close(fd_dsp);
		    				fd_dsp = -1;
		    				free(audio_buffer);
		    				audio_buffer = NULL;
		    			}
        			}
        			break;
        		case 'd': /* reset */
        			cfg_default();
        			write(fd_connect, "D", 1);
        			break;
        		case 'f': /* faster */
        			motor_speed++;
        			if (moving) {
        				char cmd[64];
        				snprintf(cmd, 64, "mnft_test motor left %d right %d", reverse * ((int) motor_speed), reverse * ((int) motor_speed));
        				system("mnft_test motor left 0 right 0");
        				system(cmd);
        			}
        			write(fd_connect, "m", 1);
        			write(fd_connect, &motor_speed, 1);
        			break;
        		case 's': /* slower */
        			motor_speed--;
        			if (moving) {
        				char cmd[64];
        				snprintf(cmd, 64, "mnft_test motor left %d right %d", reverse * ((int) motor_speed), reverse * ((int) motor_speed));
        				system("mnft_test motor left 0 right 0");
        				system(cmd);
        			}
        			write(fd_connect, "m", 1);
        			write(fd_connect, &motor_speed, 1);
        			break;
        		case 'b': /* move or stop */
        			moving = 1 - moving;
        			system("mnft_test motor left 0 right 0");
        			if (moving) {
        				char cmd[64];
        				snprintf(cmd, 64, "mnft_test motor left %d right %d", reverse * ((int) motor_speed), reverse * ((int) motor_speed));
        				system(cmd);
        				write(fd_connect, "m", 1);
	        			write(fd_connect, &motor_speed, 1);
        			}
        			break;
        		case 'a': /* reverse direction */
        			reverse = -reverse;
        			system("mnft_test motor left 0 right 0");
        			if (moving) {
        				char cmd[64];
        				snprintf(cmd, 64, "mnft_test motor left %d right %d", reverse * ((int) motor_speed), reverse * ((int) motor_speed));
        				system(cmd);
        			}
        			break;
        		case 'e': /* save motor value */
	    		{
	    			char motor_speed_str[32];
	    			char motor_speed_str_rotate[32];
	    			snprintf(motor_speed_str, 32, "%d", 0xFF-motor_speed);
	    			cfg_static_set("motor_speed", motor_speed_str);
	    			snprintf(motor_speed_str_rotate, 32, "%d", 0xFF-motor_speed_rotate);
	    			cfg_static_set("motor_speed_rotate", motor_speed_str_rotate);   	
	    			write(fd_connect, "e", 1);
	    			write(fd_connect, &motor_speed, 1);
	    			write(fd_connect, &motor_speed_rotate, 1);
	    		}
        			break;
        		case 'F': /* faster */
        			motor_speed_rotate++;
        			if (moving_rotate) {
        				char cmd[64];
        				snprintf(cmd, 64, "mnft_test motor left %d right %d", -reverse_rotate * ((int) motor_speed_rotate), reverse_rotate * ((int) motor_speed_rotate));
        				system("mnft_test motor left 0 right 0");
        				system(cmd);
        			}
        			write(fd_connect, "M", 1);
        			write(fd_connect, &motor_speed_rotate, 1);
        			break;
        		case 'S': /* slower */
        			motor_speed_rotate--;
        			if (moving_rotate) {
        				char cmd[64];
        				snprintf(cmd, 64, "mnft_test motor left %d right %d", -reverse_rotate * ((int) motor_speed_rotate), reverse_rotate * ((int) motor_speed_rotate));
        				system("mnft_test motor left 0 right 0");
        				system(cmd);
        			}
        			write(fd_connect, "M", 1);
        			write(fd_connect, &motor_speed_rotate, 1);
        			break;
        		case 'B': /* move or stop */
        			moving_rotate = 1 - moving_rotate;
        			system("mnft_test motor left 0 right 0");
        			if (moving_rotate) {
        				char cmd[64];
        				snprintf(cmd, 64, "mnft_test motor left %d right %d", -reverse_rotate * ((int) motor_speed_rotate), reverse_rotate * ((int) motor_speed_rotate));
        				system(cmd);
        				write(fd_connect, "M", 1);
	        			write(fd_connect, &motor_speed_rotate, 1);
        			}
        			break;
        		case 'A': /* reverse direction */
        			reverse_rotate = -reverse_rotate;
        			system("mnft_test motor left 0 right 0");
        			if (moving_rotate) {
        				char cmd[64];
        				snprintf(cmd, 64, "mnft_test motor left %d right %d", -reverse_rotate * ((int) motor_speed_rotate), reverse_rotate * ((int) motor_speed_rotate));
        				system(cmd);
        			}
        			break;
        		case 'i':
        		{
        			system("killall analog");
        			system("analog");
        			usleep(50000);
        			msg_analog(MESSAGE_TYPE_BASE_FIND, 0);
        		}
        			break;
        		case 'z':
        		{
        			msg_analog(MESSAGE_TYPE_BASE_FIND_CANCEL, 0);
        		}
        		break;
        		default:
        			log_msg(LOG_NOTICE, "unknown command %c", c);
        		}
        	}
        	
        	continue;
        }
        
        if (fd_cmd != -1) {
        	struct timeval tv;
        	fd_set fdsr;
        	
        	tv.tv_sec = 0;
        	tv.tv_usec = 1;
        	
        	FD_ZERO(&fdsr);
        	FD_SET(fd_cmd, &fdsr);
        	ret = select(fd_cmd+1, &fdsr, NULL, NULL, &tv);
        	if (ret < 0 && errno == EINTR) {
        		continue;
        	}
        	if (ret < 0) {
        		close(fd_cmd);
        		fd_cmd = -1;
        		continue;
        	}
        	if (FD_ISSET(fd_cmd, &fdsr)) {
        		struct sockaddr_in addr_dest;
        		socklen_t len = sizeof(struct sockaddr_in);
        		fd_connect = accept(fd_cmd, (struct sockaddr *) &addr_dest, &len);
        		if (fd_connect < 0 && (errno == EINTR || errno == EAGAIN))
        			continue;
        		if (fd_connect < 0)
        			continue;
        		log_msg(LOG_NOTICE, "command socket connected to %s", inet_ntoa(addr_dest.sin_addr));
        		set_nonblock_flag(fd_connect, 1);
        		write(fd_connect, "m", 1);
    			write(fd_connect, &motor_speed, 1);
    			write(fd_connect, "M", 1);
    			write(fd_connect, &motor_speed_rotate, 1);
        	}
        }

    } while (!num_img || n < num_img);

    gettimeofday(&tv_end, NULL);
    t_spent = (int) ((tv_end.tv_usec - tv_beg.tv_usec) / 1000 + (tv_end.tv_sec - tv_beg.tv_sec) * 1000);
    printf("Time Spent: %d\n", t_spent);
    printf("FPS: %f\n", 1000.0 * num_img / t_spent);

    video_buf = NULL;
    munmap(vmbuffer, vmbuf.size);
    close(fd_video);

    return 0;
}
