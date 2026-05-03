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

/* $Id: ledsd.c 1925 2008-05-19 10:51:45Z bagland $ */
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <syslog.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <errno.h>
#include <netinet/in.h>
#include <string.h>
#include <syslog.h>
#include <signal.h>

#include "seq.tab.h"
#include "seq.h"
#include "log.h"
#include "leds.h"
#include "misc.h"
#include "ledsd.h"

#define min(a,b) ((a)>(b))?(b):(a)

#define ON 1
#define OFF 0

static struct sequence *current_sequence;
static struct sequence *prev_sequence = NULL;
static struct seq *l0, *l1, *l2, *l3;
static int l0_next = 0, l1_next = 0, l2_next = 0, l3_next = 0;
static int l0_next_state = 0, l1_next_state = 0, l2_next_state = 0, l3_next_state = 0;
static int num_seq;

static int in_jingle = 0;

/* record is whether or not there is currently a record sequence */
static int record = 0;

static int leds[5];

/* led_switch : ON or OFF */
static int led_switch = 0;
static int activate = 1;

enum connection_state {
    DISCONNECTED,
    CONNECTED,
    USER_ON,
};

enum action {
    SEARCHING,
    READY,
    USER,
};

enum special_action {
    JINGLE,
    RECORD,
    SWITCH,
};

enum msg_type {
    CONNECTION,
    ACTION,
    STATE,
};

static struct state {
    /* leds[0] is whether or not there are leds on */
    int leds[5];
    /* type of last message received 
     *  . CONNECTION : wifi_connected, console_connected ...
     *  . ACTION : jingle, record, led switch
     *  . STATE : default, autoparking, charging, ...
     *  */
    int type;
    /* message received 
     * wifi_connected, console_connected ...
     * jingle, record, led switch
     * default, autoparking, ...
     * */
    int msg;
    /* state :
     * default, autoparking, charging, end of charge, low battery */
    int state;
    /* action :
     *  . SEARCHING
     *  . READY
     *  . USER_ON */
    int action;
    /* connection state :
     *  . DISCONNECTED ( wifi disconnected )
     *  . CONNECTED ( wifi connected / console disconnected )
     *  . USER_ON ( wifi connected / console connected ) */
    int connection;
} state = {
    .leds = { OFF, 0, 0, 0, 0},
    .type = 0,
    .msg = 0,
    .state = 0,
    .action = 0,
    .connection = 0,
};

/* list of messages to be received */
enum connection_message {
    WIFI_CONNECTED_MSG,
    WIFI_DISCONNECTED_MSG,
    CONSOLE_CONNECTED_MSG,
    CONSOLE_DISCONNECTED_MSG,
};

enum action_message {    
    JINGLE_MSG,
    RECORD_MSG,
    SWITCH_MSG,
    ACTIVATE_MSG,
    DEACTIVATE_MSG,
};

enum state_message {
    DEFAULT_MSG,
    LOW_BATTERY_MSG,
    CHARGING_MSG,
    END_OF_CHARGE_MSG,
    AUTOPARKING_MSG,
};

/* action_name_array[action][state] */
static const char *action_name_array[][6] = {
    [SEARCHING] = {
        [DEFAULT_MSG] = "searching",
        [LOW_BATTERY_MSG] = "searching_lb",
        [CHARGING_MSG] = "searching_charging",
        [END_OF_CHARGE_MSG] = "searching_end_of_charge",
        [AUTOPARKING_MSG] = "searching_ap",
        NULL
    },
    [READY] = {
        [DEFAULT_MSG] = "ready",
        [LOW_BATTERY_MSG] = "ready_lb",
        [CHARGING_MSG] = "ready_charging",
        [END_OF_CHARGE_MSG] = "ready_end_of_charge",
        [AUTOPARKING_MSG] = "ready_ap",
        NULL
    },
    [USER] = {
        [DEFAULT_MSG] = "user",
        [LOW_BATTERY_MSG] = "user_lb",
        [CHARGING_MSG] = "user_charging",
        [END_OF_CHARGE_MSG] = "user_end_of_charge",
        [AUTOPARKING_MSG] = "user_ap",
        NULL
    },
    {NULL}
};

static const char *message_name_array[4][6] = {
    [CONNECTION] = {
        [WIFI_CONNECTED_MSG] = "wifi_connected",
        [WIFI_DISCONNECTED_MSG] = "wifi_disconnected",
        [CONSOLE_CONNECTED_MSG] = "console_connected",
        [CONSOLE_DISCONNECTED_MSG] = "console_disconnected",
        NULL,
        NULL,
    },
    [ACTION] = {
        [JINGLE_MSG] = "jingle",
        [RECORD_MSG] = "record",
        [SWITCH_MSG] = "led switch",
        [ACTIVATE_MSG] = "activate",
        [DEACTIVATE_MSG] = "deactivate",
        NULL,
    },
    [STATE] = {
        [DEFAULT_MSG] = "default",
        [LOW_BATTERY_MSG] = "low_battery",
        [CHARGING_MSG] = "charging",
        [END_OF_CHARGE_MSG] = "end_of_charge",
        [AUTOPARKING_MSG] = "autoparking",
        NULL,
    },
    {NULL}
};

/* global machine state */ 
static const int machine_state[][4] = {
    /* init_state end_state message action */
    {DISCONNECTED, CONNECTED, WIFI_CONNECTED_MSG, READY},
    {CONNECTED, DISCONNECTED, WIFI_DISCONNECTED_MSG, SEARCHING},
    {CONNECTED, USER_ON, CONSOLE_CONNECTED_MSG, USER},
    {USER_ON, CONNECTED, CONSOLE_DISCONNECTED_MSG, READY},
    {USER_ON, DISCONNECTED, WIFI_DISCONNECTED_MSG, SEARCHING},
    {-1}
};

/* find next array & increment idx at the same time */
struct seq *find_next_array(struct seq *array) {
	struct seq *next_array = array;
	next_array->idx++;
	while (next_array->type != SEQ_ARRAY) {
		next_array = next_array->data.seq;
		next_array->idx++;
	}

	return next_array;
}

/* return -1 at the end & set *iter to NULL */
/* return next int & update *iter */
int seq_iter(struct seq **iter) {
	struct seq *elt = *iter;
	if (elt->type != SEQ_ARRAY) {	/* should only happen at the beginning, find first SEQ_ARRAY now */
		*iter = find_next_array(elt);
		((*iter)->data.array->idx)++;
		return (*iter)->data.array->array[0];
	} else {
		if (elt->data.array->idx == elt->data.array->n) {	/* array done */
			elt->data.array->idx = 0;
			if (elt->idx != elt->num_rep) {	/* do array again ? */
				elt->idx++;
			} else {			/* find next seq */
				struct seq *next_array = elt;
				while (next_array->idx == next_array->num_rep) {	/* while seq finish, try brother or up 1 level */
					next_array->idx = 0;
					if (next_array->next != NULL) {	/* go to brother, find first SEQ_ARRAY */
						next_array = next_array->next;
						break;
					} else {	/* no brother, up 1 level then */
						next_array = next_array->parent;
						if (next_array == NULL) {	/* no parent, no brother, stop right here, right now */
							(*iter) = NULL;
							return -1;
						}
					}
				}
				/* if we are here, next_array->idx != next_array->num_rep */
				/* do the seq one more time baby */
				*iter = find_next_array(next_array);
			}
			((*iter)->data.array->idx)++;
			return (*iter)->data.array->array[0];
		} else {				/* inc array idx */
			/* only happens at the beginning */
			if ((*iter)->idx == 0) {
				(*iter)->idx++;
			}
			/* ugly, inc array idx after return */
			return (*iter)->data.array->array[(*iter)->data.array->idx++];
		}
	}
}

/* yummy recursion */
void seq_reset(struct seq *seq) {
	seq->idx = 0;
	if (seq->type == SEQ_ARRAY) {
		seq->data.array->idx = 0;
	} else {					/* SEQ_COMPOSE */
		seq_reset(seq->data.seq);
	}

	if (seq->next != NULL) {
		seq_reset(seq->next);
	}
}

struct sequence *sequence_find(const char *id) {
	int i;
	for (i = 0; i < num_seq; i++) {
		if (!strcmp(all_sequence[i].id, id)) {
			return &all_sequence[i];
		}
	}

	return NULL;
}

void sequence_switch_to(const char *id) {
	struct sequence *next_seq;
	
	/* reset led state */
	state.leds[0] = state.leds[1] = state.leds[2] = state.leds[3] = state.leds[4] = OFF;
	
	next_seq = sequence_find(id);
	if (next_seq == NULL) {
		log_msg(LOG_ERR, "couldn't find sequence %s", id);
		return;
	}
	
	log_debug("switching sequence to %s", id);

	seq_reset(current_sequence->l0);
	seq_reset(current_sequence->l1);
	seq_reset(current_sequence->l2);
	seq_reset(current_sequence->l3);
	current_sequence = next_seq;
	l0 = current_sequence->l0;
	l1 = current_sequence->l1;
	l2 = current_sequence->l2;
	l3 = current_sequence->l3;
	l0_next = l1_next = l2_next = l3_next = 0;
	l0_next_state = l1_next_state = l2_next_state = l3_next_state = 0;

	/* reset leds */
	do_led(0, 0);
	do_led(1, 0);
	do_led(2, 0);
	do_led(3, 0);

	return;
}

void next_wait(struct seq *master, struct seq **iter, int *wait, int *led) {
	*wait = seq_iter(iter);
	if (*wait == -1) {
		seq_reset(master);
		*iter = master;
		*wait = seq_iter(iter);
	}
	*led = (0xC0000000 & *wait) >> 30;
	*wait = *wait & 0x3FFFFFFF;
}

static void update_sequence(const char *msg) {
    int i = 0;
    int found = 0;

    switch ( state.type ) {
        case ACTION:
            /* perform action */
            switch ( state.msg ) {
                int led, led_state, ret, jingle;
                char record_state[4];
                case SWITCH_MSG:
                	if (!activate) /* we do nothing in this case */ {
                		return;
                	}
                    ret = sscanf(msg, "led switch %d %d", &led, &led_state);
                    if (ret == 2 && led >= 0 && led < 4 && led_state >= 0 && led_state < 2) {
                        if ( record == 0 ) {
                            state.leds[led+1] = led_state ;
                            if (state.leds[1] == 0 && state.leds[2] == 0 && state.leds[3] == 0 && state.leds[4] == 0) {
                                state.leds[0] = OFF;
                                led_switch = 0;
                            	sequence_switch_to( action_name_array[ state.connection ][ state.state ] );
                            } else {
                                state.leds[0] = ON;
                                led_switch = 1;
                                log_debug("%d %d %d %d %d", state.leds[0], state.leds[1], state.leds[2], state.leds[3], state.leds[4]);
                                do_led(0, state.leds[1] << 1  | 0x1);
                                do_led(1, state.leds[2] << 1  | 0x1);
                                do_led(2, state.leds[3] << 1  | 0x1);
                                do_led(3, state.leds[4] << 1  | 0x1);
                            }
                        }
                        else { /* record == 1 */
                            leds[led+1] = led_state;
                            if ( leds[1] == 0 && leds[2] == 0 && leds[3] == 0 && leds[4] == 0 ) {
                                leds[0] = OFF;
                                led_switch = 0;
                            } else {
                                leds[0] = ON;
                                led_switch = 1;
                            }
                        }
                    } else {
                        log_msg(LOG_NOTICE, "led msg wrongly formatted");
                    } 
                    break;
                case DEACTIVATE_MSG:
                   if (activate) {
                	   log_debug("deactivating leds");
	                   led_switch = 1;
	                   activate = 0;
	                   state.leds[0] = ON;
	            	   do_led(0, LED_OFF);
	            	   do_led(1, LED_OFF);
	            	   do_led(2, LED_OFF);
	            	   do_led(3, LED_OFF);
                   }
            	   break;
                case ACTIVATE_MSG:
                	if (!activate) {
                    	log_debug("activating leds");
                		activate = 1;
	                	state.leds[0] = OFF;
	                	led_switch = 0;
                        sequence_switch_to( action_name_array[ state.connection ][ state.state ] );
                	}
                	break;
                case RECORD_MSG:
                    ret = sscanf(msg, "record %3s", record_state);
                    if ( ret == 1 ) {
                        if ( strncmp("on", record_state, 2) == 0 )  {
                            record = 1;
                            memcpy( leds, state.leds, sizeof( leds ) );
                            sequence_switch_to( "record" );
                        } else if ( strncmp("off", record_state, 3) == 0 ) {
                            record = 0;
                            if ( led_switch == 1 ) {
                                memcpy( state.leds, leds, sizeof( leds ) );
                                state.leds[0] = ON;
                                log_debug("%d %d %d %d %d", leds[0], leds[1], leds[2], leds[3], leds[4]);
                                do_led(0, leds[1] << 1  | 0x1);
                                do_led(1, leds[2] << 1  | 0x1);
                                do_led(2, leds[3] << 1  | 0x1);
                                do_led(3, leds[4] << 1  | 0x1);
                            }
                            else
                                sequence_switch_to( action_name_array[ state.connection ][ state.state ] );
                        }
                        else {
                            log_msg(LOG_NOTICE, "record msg wrongly formatted");
                        }
                    }
                    else {
                        log_msg(LOG_NOTICE, "record msg wrongly formatted");
                    }
                    break;
                case JINGLE_MSG:
                    /* Ignore jingle during record */
                    if ( record == 1 || led_switch == 1 )
                        break;

                    ret = sscanf(msg, "jingle %d", &jingle);
                    if ( ret == 1 && jingle >= 1 && jingle <= 8 ) {
                        char seq[8];
                        snprintf( seq, 8, "jingle%d", jingle );
                        if ( in_jingle == 0) {
                            prev_sequence = current_sequence;
                        }
                        sequence_switch_to( seq );
                        in_jingle = 1;
                    }
                    else {
                        log_msg(LOG_NOTICE, "jingle msg wrongly formatted");
                    }
                    break;
            }
            break;
        case CONNECTION:
            /* machine_state */ 
            /* 1. find transition in machine state
             * 2. load sequence */
            while ( machine_state[i][0] != -1 ) {
                /* compare init state and message */
                if ( machine_state[i][0] == state.connection && machine_state[i][2] == state.msg ) {
                    /* transition found */
                    state.connection = machine_state[i][1]; /* end state of transition */
                    state.action = machine_state[i][3];

                    if ( (state.connection != USER_ON) ) {
                        record = 0;
                        if (activate) {
                        	led_switch = 0;
                        }
                    }

                    if ( (led_switch == 0) && ( record == 0) ) {
                    	sequence_switch_to( action_name_array[ state.connection ][ state.state ] );
                    }

                    found = 1;
                    break;
                }
                i++;
            }
            if ( !found ) {
                log_msg(LOG_NOTICE, "no transition found for (%d,%d)", state.state, state.msg);
            }
            break;
        case STATE:
            /* update sequence */
            /* 1. find new name of current sequence */
            state.state = state.msg;
            if ( (record == 0) && ( led_switch == 0 ) )
                sequence_switch_to( action_name_array[ state.action ][ state.msg ] );
            break;
        default:
            log_msg(LOG_NOTICE, "Unknown type message : %d", state.type );
            break;
    }
}

void process_msg( char *msg, int size) {
    int msg_type = 0;
    int message = 0;
    int found = 0;

    log_debug("received %s", msg);

    while ( !found && (message_name_array[msg_type][0] != NULL) ) {
        message = 0;
        while ( message_name_array[msg_type][message] != NULL ) {
            const char *cur = message_name_array[msg_type][message];
            if (!strncmp( cur, msg, strlen( cur) )) {
                log_msg(LOG_DEBUG, "found match for %s, (%d,%d)", msg, msg_type, message);
                state.type = msg_type;
                state.msg = message;
                found = 1;
                break; 
            }
            message++;
        }
        msg_type++;
    }
    
    if ( found )
        update_sequence( msg );
    else
        log_debug( "Unknown message : %s", msg);
}

void sighandler(int sig) {
    if ( sig == SIGUSR1 ) {
        log_msg(LOG_NOTICE, "leds : %d %d %d %d %d", state.leds[0], state.leds[1], state.leds[2], state.leds[3], state.leds[4] );
        log_msg(LOG_NOTICE, "type : %d", state.type );
        log_msg(LOG_NOTICE, "msg : %d", state.msg );
        log_msg(LOG_NOTICE, "message name : %s", message_name_array[state.type][state.msg]);
        log_msg(LOG_NOTICE, "connection : %d", state.connection );
        log_msg(LOG_NOTICE, "state : %d %s", state.state, action_name_array[ state.connection ][ state.state ] );
        log_msg(LOG_NOTICE, "action : %d", state.action );
    }
}

int main(int argc, char *argv[]) {
	int opt;
	char *seq_file = NULL;
	FILE *config_file;
	int do_daemon = 1;
	int port = LEDSD_PORT;
	int ret;
	int sock;
	struct sockaddr_in sockaddr_from;
	fd_set fdsr;

    signal(SIGUSR1, sighandler);

	while ((opt = getopt(argc, argv, "p:c:d")) != -1) {
		switch (opt) {
			case 'c':
				seq_file = optarg;
				break;
			case 'd':
				do_daemon = 0;
				break;
			case 'p':
				if (is_integer(optarg, 0, 0, &port)) {
					fprintf(stderr, "%s not a valid port", optarg);
					exit(1);
				}
				break;
			default:
				fprintf(stderr, "Usage: %s -c config_file [-d]\n", argv[1]);
				exit(1);
				break;
		}
	}

	if (do_daemon) {
		if (daemon(1, 0)) {		/* keep current directory for configuration file */
			perror("Couldn't daemonize:");
		}
		log_init(LOG_SYSLG, "leds");
	} else {
		log_init(LOG_STDERR, "leds");
	}

	log_msg(LOG_NOTICE, "Starting leds daemon");

	if (init_led()) {
		exit(1);
	}

	config_file = fopen(seq_file, "r");
	if (config_file == NULL) {
		log_perror(LOG_ERR, "Open file:");
		exit(1);
	}

	set_file(config_file);
	yyparse();
	if (parse_error) {
		log_msg(LOG_ERR, "Error parsing %s", seq_file);
		return 1;
	}
	fclose(config_file);
	num_seq = cur_seq + 1;
	log_msg(LOG_NOTICE, "%d leds sequences found", num_seq);

	/* setup socket */
	if ((sock = socket(PF_INET, SOCK_DGRAM, 0)) == -1) {
		perror("socket");
		return 1;
	}

	sockaddr_from.sin_family = AF_INET;
	sockaddr_from.sin_port = htons(LEDSD_PORT);
	sockaddr_from.sin_addr.s_addr = htonl(INADDR_ANY);

	if (bind(sock, (struct sockaddr *) &sockaddr_from, sizeof(struct sockaddr_in)) == -1) {
		perror("bind");
		return 1;
	}

	/* non blocking socket */
	set_nonblock_flag(sock, 1);

	current_sequence = sequence_find("searching");
	prev_sequence = current_sequence;
	l0 = current_sequence->l0;
	l1 = current_sequence->l1;
	l2 = current_sequence->l2;
	l3 = current_sequence->l3;

	while (1) {
		char msg[50];
		struct timeval tv;
		int fd_max;
		int rd;
		int wait;

		FD_ZERO(&fdsr);
		FD_SET(sock, &fdsr);
		fd_max = sock + 1;


		if (state.leds[0] == ON) { /* leds are on, no sequence, wait for next msg */
			while ( (ret = select(fd_max, &fdsr, NULL, NULL, NULL)) == -1 && (errno == EINTR) );
		} else {
            if ( ( in_jingle == 1 )
                 && ( l0->type == SEQ_ARRAY)
                 && ( l0->next == NULL)
                 && ( l0->data.array->idx == l0->data.array->n )
                 && ( l0->idx == l0->num_rep )
                 && ( l0->parent == NULL ) ) {

                in_jingle = 0;
                seq_reset( current_sequence->l0 );
                seq_reset( current_sequence->l1 );
                seq_reset( current_sequence->l2 );
                seq_reset( current_sequence->l3 );
                current_sequence = prev_sequence;

                l0 = current_sequence->l0;
                l1 = current_sequence->l1;
                l2 = current_sequence->l2;
                l3 = current_sequence->l3;
                l0_next = l1_next = l2_next = l3_next = 0;
                l0_next_state = l1_next_state = l2_next_state = l3_next_state = 0;

                do_led(0, 0);
                do_led(1, 0);
                do_led(2, 0);
                do_led(3, 0);
                
            }

			if (l0_next == 0) {
				next_wait(current_sequence->l0, &l0, &l0_next, &l0_next_state);
			}
			if (l1_next == 0) {
				next_wait(current_sequence->l1, &l1, &l1_next, &l1_next_state);
			}
			if (l2_next == 0) {
				next_wait(current_sequence->l2, &l2, &l2_next, &l2_next_state);
			}
			if (l3_next == 0) {
				next_wait(current_sequence->l3, &l3, &l3_next, &l3_next_state);
			}
		
			wait = min(min(l0_next, l1_next), min(l2_next, l3_next));
			l0_next -= wait;
			l1_next -= wait;
			l2_next -= wait;
			l3_next -= wait;
			/* at that point we should wait *wait* ms for the leds whose *ln_next* is 0 */
			tv.tv_usec = (wait % 1000) * 1000;
			tv.tv_sec = (wait / 1000);
		
			// log_msg(LOG_DEBUG, "%d,%03d ms till next event", (int) tv.tv_sec, (int) tv.tv_usec / 1000);
			while ( (ret = select(fd_max, &fdsr, NULL, NULL, &tv)) == -1 && (errno == EINTR) );
		}

		if (ret == 0) {
			if (l0_next == 0) {
				do_led(0, l0_next_state);
			}
			if (l1_next == 0) {
				do_led(1, l1_next_state);
			}
			if (l2_next == 0) {
				do_led(2, l2_next_state);
			}
			if (l3_next == 0) {
				do_led(3, l3_next_state);
			}
		} else if (ret == -1) {
			log_perror(LOG_ERR, "select on udp socket");
			exit(1);
		} else {
			memset(msg, 0, sizeof(msg));
			rd = read(sock, msg, sizeof(msg));
			if (rd == 1) {
				if (errno == EAGAIN || errno == EINTR) {
					continue;
				} else {
					log_perror(LOG_ERR, "Read on udp socket");
					exit(1);
				}
			} else {
				process_msg(msg, rd);
			}
		}
	}

	return 0;
}
