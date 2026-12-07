// Link layer protocol implementation

#include "link_layer.h"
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

#define BUF_SIZE 256

// MISC
#define _POSIX_SOURCE 1 // POSIX compliant source

typedef enum STATE {START, FINAL, A_RCV, C_RCV, BCC, FLAG_RCV} stateMachine;

stateMachine state;

LinkLayer connParam;

struct termios oldtio, newtio;

int alarmEnabled = FALSE;
int alarmCount = 0;

int retransmissions=0;


unsigned char informationFrameNumber = 0x00;
unsigned int nr = 1;

// Alarm function handler
void alarmHandler(int signal)
{
    alarmEnabled = FALSE;
    alarmCount++;

    printf("            ---->Alarm #%d<----\n", alarmCount);
}

volatile int STOP = FALSE;

int ack(int fd, int error) {
    unsigned char ack[5];
    ack[0] = 0x7E;
    ack[1] = 0x01;
    if (error) {
        ack[2] = 0x01;
        if (nr == 1) ack[2] |= 0x80;
    } else {
        ack[2] = 0x05;
        if (nr == 0) ack[2] |= 0x80;
    }
    ack[3] = ack[1] ^ ack[2];
    ack[4] = 0x7E;

    if (write(fd, ack, 5) == -1) {
        printf("Error writing (N)ACK\n");
        return -1;
    }

    return 0;
}
////////////////////////////////////////////////
// LLOPEN
////////////////////////////////////////////////
int llopen(LinkLayer connectionParameters)
{
    // Set alarm function handler
    (void)signal(SIGALRM, alarmHandler);

    connParam=connectionParameters;

    int fd = open(connectionParameters.serialPort, O_RDWR | O_NOCTTY);

    if (fd < 0)
    {
        perror(connectionParameters.serialPort);
        exit(-1);
    }
    else printf("    Llopen: serial port open.\n");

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

    printf("    Llopen: New termios structure set\n");

    // Create string to send
    
    if(connectionParameters.role==LlTx){ printf("    Llopen: LlTx.\n");
        unsigned char set[6] = {0};
        unsigned char ua[1] = {0};
        set[0]=0x7E;
        set[1]=0x03;
        set[2]=0x03;
        set[3]=set[1]^set[2];
        set[4]=0x7E;

        // In non-canonical mode, '\n' does not end the writing.
        // Test this condition by placing a '\n' in the middle of the buffer.
        // The whole buffer must be sent even with the '\n'.
        set[5] = '\n';
        state=START;


        // Wait until all bytes have been written to the serial port
        sleep(1);
        
        int total_bytes=0;

        while (STOP == FALSE && alarmCount<=connectionParameters.nRetransmissions){
            printf("    Llopen: Retransmission number %d.\n", alarmCount);
            if (alarmEnabled == FALSE){
                int bytes = write(fd, set, 6);
                alarm(connectionParameters.timeout); // Set alarm to be triggered in 3s
                alarmEnabled = TRUE;
                printf("    Llopen: SET->%d bytes written\n", bytes);
            }

            while(state!=FINAL && alarmEnabled){
                
                int bytes = read(fd, ua, 1);
                total_bytes+=bytes;
                if(bytes<=0)continue;
                switch(state){
                    case START:
                        if(ua[0]==0x7E){state=FLAG_RCV;}
                        break;
                    case FLAG_RCV:
                        if(ua[0]==0x7E) state=FLAG_RCV;
                        else if(ua[0]==0x01){state=A_RCV;}
                        else state=START;
                        break;
                    case A_RCV:
                        if(ua[0]==0x7E) state=FLAG_RCV;
                        else if(ua[0]==0x07) {state=C_RCV;}
                        else state=START;
                        break;
                    case C_RCV:
                        if(ua[0]==0x7E) state=FLAG_RCV;
                        else if(ua[0]==(0x01^0x07)) {state=BCC;}
                        else state=START;
                        break;
                    case BCC:
                        if(ua[0]==0x7E) {state=FINAL;}
                        else state=START;
                        break;
                }
            }
        
            
            if (state==FINAL){
                printf("    Llopen: received UA\n");
                STOP=TRUE;
                alarm(0);
            }

        }
        if(alarmCount>=connParam.nRetransmissions){
            printf("    Llopen: number of retransmissions exceeded\n");
            return -1;
        }
    }
    else if(connectionParameters.role==LlRx){ printf("    Llopen: LlRx.\n");
        unsigned char buf[1] = {0};
        unsigned char ua[6] = {0};
        state=START;
        int bytes;

        while (state!=FINAL){
            if (bytes = read(fd, buf, 1)<0) continue;
            switch(state){
                case START:
                    if(buf[0]==0x7E){state=FLAG_RCV;}
                    break;
                case FLAG_RCV:
                    if(buf[0]==0x7E) {state=FLAG_RCV;}
                    else if(buf[0]==0x03){state=A_RCV;}
                    else state=START;
                    break;
                case A_RCV:
                    if(buf[0]==0x7E) {state=FLAG_RCV;}
                    else if(buf[0]==0x03) state=C_RCV;
                    else state=START;
                    break;
                case C_RCV:
                    if(buf[0]==0x7E) {state=FLAG_RCV;}
                    else if(buf[0]==(0x03^0x03)) state=BCC;
                    else state=START;
                    break;
                case BCC:
                    if(buf[0]==0x7E) {state=FINAL;}
                    else state=START;
                    break;
            }
        }

        ua[0] = 0x7E;
        ua[1] = 0x01;
        ua[2] = 0x07;
        ua[3] = ua[1]^ua[2];
        ua[4] = 0x7E;
        ua[5] = '\0';
        printf("    Llopen: received SET\n");
        int bytes_sent = write(fd, ua, 6);
        printf("    Llopen: UA->%d bytes written\n", bytes_sent);
    }

    return fd;
}

////////////////////////////////////////////////
// LLWRITE
////////////////////////////////////////////////
int llwrite(int fd, const unsigned char *buf, int bufSize)
{
    // Set alarm function handler
    (void)signal(SIGALRM, alarmHandler);

    unsigned char informationFrame[MAX_PAYLOAD_SIZE*2+6] = {0};
    unsigned char bcc2=0x00;
    
    informationFrame[0]=0x7E;
    informationFrame[1]=0x03;
    informationFrame[2]=informationFrameNumber; //0x00->Information frame number 0; 0x40->Information frame number 1
    informationFrame[3]= informationFrame[1] ^ informationFrame[2];

    int j=4;
    for(int i=0;i<bufSize;i++){
        bcc2 = bcc2 ^ buf[i];

        //stuffing
        if(buf[i]==0x7E){
            informationFrame[j]=0x7D;
            j++;
            informationFrame[j]=0x5E;
            j++;
        }
        else if(buf[i]==0x7D){
            informationFrame[j]=0x7D;
            j++;
            informationFrame[j]=0x5D;
            j++;
        }
        else{
            informationFrame[j]=buf[i];
            j++;
        }
    }

    //bcc2 stuffing
    if(bcc2==0x7E){
        informationFrame[j]=0x7D;
        j++;
        informationFrame[j]=0x5E;
        j++;
    }
    else if(bcc2==0x7D){
        informationFrame[j]=0x7D;
        j++;
        informationFrame[j]=0x5D;
        j++;
    }
    else{
        informationFrame[j]=bcc2;
        j++;
    }
    informationFrame[j]=0x7E;
    j++;

    unsigned char received[1] = {0};
    alarmEnabled = FALSE;
    alarmCount = 0;
    retransmissions=0;

    STOP = FALSE;
    while (STOP == FALSE && alarmCount<=connParam.nRetransmissions){
        if(retransmissions>connParam.nRetransmissions){
            printf("    Llwrite: Number of retransmissions exceeded\n");
            return -1;
        }
        printf("    Llwrite: Retransmission number %d.\n", alarmCount);
        if (alarmEnabled == FALSE){
            int bytes = write(fd, informationFrame, j);
            alarm(connParam.timeout); // Set alarm
            alarmEnabled = TRUE;
            printf("        Llwrite: Information Frame Ns=%d->%d bytes written\n", informationFrameNumber%63, bytes);
        }

        state=START;
        unsigned char c_value;

        while(state!=FINAL && alarmEnabled){
                
                int bytes = read(fd, received, 1);
                if(bytes<=0)continue;
                switch(state){
                    case START:
                        if(received[0]==0x7E){state=FLAG_RCV;}
                        break;
                    case FLAG_RCV:
                        if(received[0]==0x01){state=A_RCV;}
                        else state=START;
                        break;
                    case A_RCV:
                        if(received[0]==0x7E) state=FLAG_RCV;
                        else if(received[0]==0x85 || received[0]==0x05 || received[0]==0x81 || received[0]==0x01) {
                            state=C_RCV;
                            c_value=received[0];
                        }
                        else state=START;
                        break;
                    case C_RCV:
                        if(received[0]==0x7E) state=FLAG_RCV;
                        else if(received[0]==(0x01^c_value)) {state=BCC;}
                        else state=START;
                        break;
                    case BCC:
                        if(received[0]==0x7E) {
                            state=FINAL;
                            alarm(0);
                        }
                        else state=START;
                        break;
                    default:
                        break;
                }
        }
        if(state==FINAL && (c_value==0x85 || c_value==0x05)){
            STOP=TRUE;
            if(informationFrameNumber==0x00) informationFrameNumber=0x40;
            else if(informationFrameNumber==0x40) informationFrameNumber=0x00;
        }
        if(state==FINAL && (c_value==0x81 || c_value==0x01)){
            printf("        Llwrite: received REJ.\n");
            alarmEnabled = FALSE;
            continue;
        }
        retransmissions++;
    }

    if(alarmCount>=connParam.nRetransmissions){
        printf("    Llwrite: number of retransmissions exceeded\n");
        return -1;
    }
    if(state==FINAL){
        printf("        Llwrite: received RR.\n");
        return j;
    }
    else return -1;
    
}

////////////////////////////////////////////////
// LLREAD
////////////////////////////////////////////////
int llread(int fd, unsigned char *packet)
{
    unsigned char frame[MAX_PAYLOAD_SIZE];
    unsigned char bcc2 = 0x00;
    int frameSize = 0;
    unsigned int duplicate = 0;

    state = START;
    unsigned int isEscapeChar = 0;
    unsigned char received[1] = {0};

    unsigned char c_value;
    
    while (state != FINAL) {
        int bytes = read(fd, received, 1);
        if (bytes <= 0) continue;
        switch (state) {
            case START:
                if (received[0] == 0x7E) {
                    state = FLAG_RCV;
                }
                break;
            case FLAG_RCV:
                if (received[0] == 0x7E) {
                    frameSize = 0;
                    state = FLAG_RCV;
                } else if (received[0] == 0x03) {
                    state = A_RCV;
                } else {
                    state = START;
                }
                break;
            case A_RCV:
                if (received[0] == 0x7E) {
                    state = FLAG_RCV;
                } else if (received[0] == 0x00) {
                    if (nr == 1) {
                        state = C_RCV;
                    } else {
                        nr = 1;
                        duplicate = 1;
                    }
                    c_value=received[0];
                } else if (received[0] == 0x40) {
                    if (nr == 0) {
                        state = C_RCV;
                    } else {
                        nr = 0;
                        duplicate = 1;
                    }
                    c_value=received[0];
                } else {
                    state = START;
                }
                break;
            case C_RCV:
                if (received[0] == 0x7E) {
                    state = FLAG_RCV;
                } else if (received[0] == (0x03 ^ c_value)) {
                    state = BCC;
                } else {
                    state = START;
                }
                break;
            case BCC:
                if (received[0] == 0x7E) {
                    state = FINAL;
                } else if (received[0] == 0x7D) { //destuffing
                    isEscapeChar = 1;
                } else if (isEscapeChar) {
                    if (received[0] == 0x5E) {
                        frame[frameSize] = 0x7E;
                    } else if (received[0] == 0x5D) {
                        frame[frameSize] = 0x7D;
                    }
                    isEscapeChar=0;
                    frameSize++;
                } else {
                    frame[frameSize] = received[0];
                    frameSize++;
                }
                break;
        }
    }

    // Calculate BCC2 and check for errors
    for (int i = 0; i < frameSize - 1; i++) {
        bcc2 ^= frame[i];
    }

    if (duplicate) { printf("        Llread: Information Frame duplicated->received Ns=%d expected Ns=%d\n", nr, (nr+1)%2);
        ack(fd, 0);
        duplicate = 0;
    } else if (bcc2 == frame[frameSize - 1]) { printf("        Llread: Information Frame Ns=%d received successfully (RR%d sent)\n", (nr+1)%2, nr);
        ack(fd, 0);
        if (nr == 0) nr = 1;
        else nr = 0;
    } else { printf("        Llread: Information Frame Ns=%d rejected (REJ%d sent)\n", (nr+1)%2, nr);
        ack(fd, 1);
    }

    frame[frameSize-1] = '\0'; // Null-terminate the frame (substitute bcc2)

    memcpy(packet, frame, frameSize-1);

    return frameSize-1;
}



////////////////////////////////////////////////
// LLCLOSE
////////////////////////////////////////////////
int llclose(int fd)
{
    printf("Llclose: start.\n");
    // Set alarm function handler
    (void)signal(SIGALRM, alarmHandler);
    

    if(connParam.role==LlTx){ printf("    Llclose: LlTx.\n");
        unsigned char disc_s[6] = {0};
        unsigned char disc_r[1] = {0};
        disc_s[0]=0x7E;
        disc_s[1]=0x03;
        disc_s[2]=0x0B;
        disc_s[3]=disc_s[1]^disc_s[2];
        disc_s[4]=0x7E;
        disc_s[5] = '\n';

        alarmEnabled=FALSE;
        alarmCount=0;
        STOP=FALSE;
        state=START;

        // Wait until all bytes have been written to the serial port
        sleep(1);

        while (STOP == FALSE && alarmCount<=connParam.nRetransmissions){
            printf("    Llclose: Retransmission number %d.\n", alarmCount);
            if (alarmEnabled == FALSE){
                int bytes = write(fd, disc_s, 6);
                alarm(connParam.timeout); // Set alarm
                alarmEnabled = TRUE;
                if(bytes>0) printf("    Llclose: DISC_tx->%d bytes written\n", bytes);
            }

            while(state!=FINAL && alarmEnabled){
                
                int bytes = read(fd, disc_r, 1);
                if(bytes<=0)continue;
                switch(state){
                    case START:
                        if(disc_r[0]==0x7E){state=FLAG_RCV;}
                        break;
                    case FLAG_RCV:
                        if(disc_r[0]==0x7E) state=FLAG_RCV;
                        else if(disc_r[0]==0x01){state=A_RCV;}
                        else state=START;
                        break;
                    case A_RCV:
                        if(disc_r[0]==0x7E) state=FLAG_RCV;
                        else if(disc_r[0]==0x0B) {state=C_RCV;}
                        else state=START;
                        break;
                    case C_RCV:
                        if(disc_r[0]==0x7E) state=FLAG_RCV;
                        else if(disc_r[0]==(0x01^0x0B)) {state=BCC;}
                        else state=START;
                        break;
                    case BCC:
                        if(disc_r[0]==0x7E) {
                            state=FINAL;
                            STOP=TRUE;
                            alarm(0);
                            printf("    Llclose: received DISC_rx\n");
                        }
                        else state=START;
                        break;
                    default:
                        break;
                }    
            }
        }

        if(alarmCount>=connParam.nRetransmissions){
            printf("    Llclose: number of retransmissions exceeded\n");
            return -1;
        }

        unsigned char ua[5];
        ua[0]=0x7E;
        ua[1]=0x03;
        ua[2]=0x07;
        ua[3]=(ua[1]^ua[2]);
        ua[4]=0x7E;

        int bytes=write(fd, ua, 5);
        sleep(1);
        printf("    Llclose: UA->%d bytes written\n", bytes);
    }
    else if(connParam.role==LlRx){ printf("    Llclose: LlRx.\n");
        unsigned char disc_s[1] = {0};
        unsigned char disc_r[5];
        unsigned char ua[5] = {0};
        state=START;

        while (state!=FINAL){
            int bytes = read(fd, disc_s, 1);
            if(bytes<=0)continue;
            switch(state){
                    case START:
                        if(disc_s[0]==0x7E){state=FLAG_RCV;}
                        break;
                    case FLAG_RCV:
                        if(disc_s[0]==0x7E) state=FLAG_RCV;
                        else if(disc_s[0]==0x03){state=A_RCV;}
                        else state=START;
                        break;
                    case A_RCV:
                        if(disc_s[0]==0x7E) state=FLAG_RCV;
                        else if(disc_s[0]==0x0B) {state=C_RCV;}
                        else state=START;
                        break;
                    case C_RCV:
                        if(disc_s[0]==0x7E) state=FLAG_RCV;
                        else if(disc_s[0]==(0x03^0x0B)) {state=BCC;}
                        else state=START;
                        break;
                    case BCC:
                        if(disc_s[0]==0x7E) {
                            state=FINAL;
                            STOP=TRUE;
                            alarm(0);
                            printf("    Llclose: received DISC_tx\n");
                        }
                        else state=START;
                        break;
                    default:
                        break;
                }
        }

        disc_r[0] = 0x7E;
        disc_r[1] = 0x01;
        disc_r[2] = 0x0B;
        disc_r[3] = disc_r[1]^disc_r[2];
        disc_r[4] = 0x7E;

        alarmEnabled=FALSE;
        alarmCount=0;
        STOP=FALSE;
        state=START;

        // Wait until all bytes have been written to the serial port
        sleep(1);

        while (STOP == FALSE && alarmCount<=connParam.nRetransmissions){

            if (alarmEnabled == FALSE){
                int bytes = write(fd, disc_r, 5);
                alarm(connParam.timeout); // Set alarm to be triggered in 3s
                alarmEnabled = TRUE;
                printf("    Llclose: DISC_rx->%d bytes written\n", bytes);
            }

            while(state!=FINAL && alarmEnabled){
                
                int bytes = read(fd, ua, 1);
                if(bytes<=0)continue;
                switch(state){
                    case START:
                        if(ua[0]==0x7E){state=FLAG_RCV;}
                        break;
                    case FLAG_RCV:
                        if(ua[0]==0x7E) state=FLAG_RCV;
                        else if(ua[0]==0x03){state=A_RCV;}
                        else state=START;
                        break;
                    case A_RCV:
                        if(ua[0]==0x7E) state=FLAG_RCV;
                        else if(ua[0]==0x07) {state=C_RCV;}
                        else state=START;
                        break;
                    case C_RCV:
                        if(ua[0]==0x7E) state=FLAG_RCV;
                        else if(ua[0]==(0x03^0x07)) {state=BCC;}
                        else state=START;
                        break;
                    case BCC:
                        if(ua[0]==0x7E) {
                            state=FINAL;
                            STOP=TRUE;
                            alarm(0);
                            printf("    Llclose: received UA\n");
                        }
                        else state=START;
                        break;
                    default:
                        break;
                }
            }
        }

        if(alarmCount>=connParam.nRetransmissions){
            printf("    Llclose: number of retransmissions exceeded\n");
            return -1;
        }
    }
    // Restore the old port settings
    if (tcsetattr(fd, TCSANOW, &oldtio) == -1)
    {
        perror("tcsetattr");
        exit(-1);
    }
    sleep(1);
    close(fd);

    return 1;
}
