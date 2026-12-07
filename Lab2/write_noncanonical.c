// Write to serial port in non-canonical mode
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
#include <signal.h>

// Baudrate settings are defined in <asm/termbits.h>, which is
// included by <termios.h>
#define BAUDRATE B38400
#define _POSIX_SOURCE 1 // POSIX compliant source

#define FALSE 0
#define TRUE 1

#define BUF_SIZE 256

typedef enum STATE {START, FINAL, A_RCV, C_RCV, BCC, FLAG_RCV} stateMachine;

stateMachine state;

int alarmEnabled = FALSE;
int alarmCount = 0;

// Alarm function handler
void alarmHandler(int signal)
{
    alarmEnabled = FALSE;
    alarmCount++;

    printf("Alarm #%d\n", alarmCount);
}

volatile int STOP = FALSE;

int main(int argc, char *argv[])
{
    
    // Set alarm function handler
    (void)signal(SIGALRM, alarmHandler);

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

    // Open serial port device for reading and writing, and not as controlling tty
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
    newtio.c_cc[VTIME] = 1; // Inter-character timer unused
    newtio.c_cc[VMIN] = 0;  // Blocking read until 5 chars received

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

    // Create string to send
    unsigned char buf[BUF_SIZE] = {0};
    unsigned char ua[BUF_SIZE] = {0};

    buf[0]=0x7E;
    buf[1]=0x03;
    buf[2]=0x03;
    buf[3]=buf[1]^buf[2];
    buf[4]=0x7E;

    // In non-canonical mode, '\n' does not end the writing.
    // Test this condition by placing a '\n' in the middle of the buffer.
    // The whole buffer must be sent even with the '\n'.
    buf[5] = '\n';
    state=START;


    // Wait until all bytes have been written to the serial port
    sleep(1);
    int bytes;

    while (STOP == FALSE && alarmCount<4)
        {
            if (alarmEnabled == FALSE)
            {
                int bytes = write(fd, buf, BUF_SIZE);
                alarm(3); // Set alarm to be triggered in 3s
                printf("%d bytes written\n", bytes);
                alarmEnabled = TRUE;
            }
            while(state!=FINAL && alarmEnabled){
                
                bytes = read(fd, ua, 1);
                if(bytes<=0)continue;
                switch(state){
                    case START:
                        if(ua[0]==0x7E){state=FLAG_RCV;}
                        break;
                    case FLAG_RCV:
                        if(ua[0]==0x7E) state=FLAG_RCV;
                        else if(ua[0]==0x01){state=A_RCV;ua[1]=ua[0];}
                        else state=START;
                        break;
                    case A_RCV:
                        if(ua[0]==0x7E) state=FLAG_RCV;
                        else if(ua[0]==0x07) {state=C_RCV;ua[2]=ua[0];}
                        else state=START;
                        break;
                    case C_RCV:
                        if(ua[0]==0x7E) state=FLAG_RCV;
                        else if(ua[0]==0x01^0x07) {state=BCC;ua[3]=ua[0];}
                        else state=START;
                        break;
                    case BCC:
                        if(ua[0]==0x7E) {state=FINAL;ua[4]=ua[0];}
                        else state=START;
                        break;
                }
            }
        
            ua[5] = '\0'; // Set end of string to '\0', so we can printf
            
            if (state==FINAL){
                printf("received ua\n");
                for(int i=0;i<5;i++){
                   printf("var = 0x%02X\n", (unsigned int)(ua[i] & 0xFF));
                }
                STOP=TRUE;
                alarm(0);
            }
            }
        

    // Restore the old port settings
    if (tcsetattr(fd, TCSANOW, &oldtio) == -1)
    {
        perror("tcsetattr");
        exit(-1);
    }

    close(fd);

    return 0;
}
