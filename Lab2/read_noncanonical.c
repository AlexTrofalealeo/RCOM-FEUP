// Read from serial port in non-canonical mode
//
// Modified by: Eduardo Nuno Almeida

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

// Baudrate settings are defined in <asm/termbits.h>, which is
// included by <termios.h>
#define BAUDRATE B38400
#define _POSIX_SOURCE 1 // POSIX compliant source

#define FALSE 0
#define TRUE 1

#define BUF_SIZE 256

typedef enum STATE {START, FINAL, A_RCV, C_RCV, BCC, FLAG_RCV} stateMachine;

stateMachine state;

volatile int STOP = FALSE;

int main(int argc, char *argv[])
{
    // Program usage: Uses either COM1 or COM2
    const char *serialPortName = argv[1];

    if (argc < 2)
    {
        printf("Incorrect program usage\n"
               "Usage: %s <SerialPort>\n"
               "Example: %s /dev/ttyS1\n",
               argv[0],
               argv[0]);
        exit(1);
    }

    // Open serial port device for reading and writing and not as controlling tty
    // because we don't want to get killed if linenoise sends CTRL-C.
    int fd = open(serialPortName, O_RDWR | O_NOCTTY);
    if (fd < 0)
    {
        perror(serialPortName);
        exit(-1);
    }

    struct termios oldtio;
    struct termios newtio;

    // Save current port settings
    if (tcgetattr(fd, &oldtio) == -1)
    {
        perror("tcgetattr");
        exit(-1);
    }

    // Clear struct for new port settings
    memset(&newtio, 0, sizeof(newtio));

    newtio.c_cflag = BAUDRATE | CS8 | CLOCAL | CREAD;
    newtio.c_iflag = IGNPAR;
    newtio.c_oflag = 0;

    // Set input mode (non-canonical, no echo,...)
    newtio.c_lflag = 0;
    newtio.c_cc[VTIME] = 0; // Inter-character timer unused
    newtio.c_cc[VMIN] = 5;  // Blocking read until 5 chars received

    // VTIME e VMIN should be changed in order to protect with a
    // timeout the reception of the following character(s)

    // Now clean the line and activate the settings for the port
    // tcflush() discards data written to the object referred to
    // by fd but not transmitted, or data received but not read,
    // depending on the value of queue_selector:
    //   TCIFLUSH - flushes data received but not read.
    tcflush(fd, TCIOFLUSH);

    // Set new port settings
    if (tcsetattr(fd, TCSANOW, &newtio) == -1)
    {
        perror("tcsetattr");
        exit(-1);
    }

    printf("New termios structure set\n");

    // Loop for input
    unsigned char buf[BUF_SIZE + 1] = {0}; // +1: Save space for the final '\0' char
    unsigned char ua[BUF_SIZE + 1] = {0};
    state=START;
    int bytes;

    while (state!=FINAL)
    {
        // Returns after 5 chars have been input
        bytes = read(fd, buf, 1);
        switch(state){
            case START:
                if(buf[0]==0x7E){state=FLAG_RCV; printf("1\n");}
                break;
            case FLAG_RCV:
                if(buf[0]==0x7E) {state=FLAG_RCV; printf("sdfo8asd\n");}
                else if(buf[0]==0x03){state=A_RCV; printf("2\n");}
                else state=START;
                break;
            case A_RCV:
                if(buf[0]==0x7E) {state=FLAG_RCV; printf("3\n");}
                else if(buf[0]==0x03) state=C_RCV;
                else state=START;
                break;
            case C_RCV:
                if(buf[0]==0x7E) {state=FLAG_RCV; printf("4\n");}
                else if(buf[0]==0x03^0x03) state=BCC;
                else state=START;
                break;
            case BCC:
                if(buf[0]==0x7E) {state=FINAL; printf("5\n");}
                else state=START;
                break;
        }
        //printf("var = 0x%02X\n", (unsigned int)(buf[0] & 0xFF));
    }

        ua[0] = 0x7E;
        ua[1] = 0x01;
        ua[2] = 0x07;
        ua[3] = ua[1]^ua[2];
        ua[4] = 0x7E;
        ua[5] = '\0';
        printf("Received SET\n");
        
        
        
        int bytes_sent = write(fd, ua, BUF_SIZE);
        printf("%d bytes written\n", bytes_sent);
    

    // The while() cycle should be changed in order to respect the specifications
    // of the protocol indicated in the Lab guide

    // Restore the old port settings
    if (tcsetattr(fd, TCSANOW, &oldtio) == -1)
    {
        perror("tcsetattr");
        exit(-1);
    }

    close(fd);

    return 0;
}
