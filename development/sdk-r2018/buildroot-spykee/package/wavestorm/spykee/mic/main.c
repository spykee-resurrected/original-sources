#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <math.h>

#include "fourier.h"
#include "mic.h" 

int main(int argc, char **argv)
{
    int i;
    int fd;
    struct stat sb;
    int16_t *data = NULL;
    float dom_freq, amp_max;
    float **amplitude = NULL;
    
    if ( argc != 2 ) {
        fprintf(stderr,"usage : %s file\n", argv[0]);
        exit(1);
    }

    fd = open( argv[1], O_RDONLY);

    if ( fd == -1 ) {
        perror("open");
        exit(1);
    }

    if ( fstat(fd, &sb) == -1 ) {
        perror("fstat");
        exit(1);
    }

    data = mmap( NULL, sb.st_size, PROT_READ, MAP_PRIVATE, fd, 0);

    if (data == MAP_FAILED) {
        perror("mmap");
        exit(1);
    }
    
    samples_fft(sb.st_size/sizeof(int16_t), data, 16000, &amplitude, &dom_freq, &amp_max);

    fprintf(stderr,"dominant frequency : %f\n", dom_freq);
    fprintf(stderr,"amplitude max : %f\n", amp_max);

    for ( i = 1; i <  sb.st_size/ 4; i++) {
        fprintf(stdout,"%f\t%f\n", amplitude[0][i], amplitude[1][i]);
    }
    	
    /* should also free amplitude ... */
    close(fd);

    return 0;
}
