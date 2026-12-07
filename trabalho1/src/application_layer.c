// Application layer protocol implementation

#include "application_layer.h"
#include "link_layer.h"

void applicationLayer(const char *serialPort, const char *role, int baudRate, int nTries, int timeout, const char *filename)
{
    //Connection Parameters
    LinkLayer connectionParameters;
    strcpy(connectionParameters.serialPort, serialPort);
    if(strcmp(role, "tx")==0) connectionParameters.role = LlTx;
    else if(strcmp(role, "rx")==0) connectionParameters.role = LlRx;
    else{
        printf("Role failed\n");
        exit(-1);
    }
    connectionParameters.baudRate=baudRate;
    connectionParameters.nRetransmissions=nTries;
    connectionParameters.timeout=timeout;
    printf("Connection Parameters ready.\n");
    printf("|------------------------------------------------------------------|\n");
    printf("Llopen: start.\n");
    //llopen
    int fd;
    if((fd = llopen(connectionParameters))<0){
        printf("Connection failed\n");
        exit(-1);
    }
    printf("Llopen: end.\n");
    printf("|------------------------------------------------------------------|\n");

    FILE* file;
    //llwrite
    if(connectionParameters.role==LlTx){ printf("Llwrite: start.\n");
        unsigned char control[MAX_PAYLOAD_SIZE];
        unsigned char data[MAX_PAYLOAD_SIZE];

        if(strlen(filename)>255){
            printf("Filename too big\n");
            exit(-1);
        }
        if((file = fopen(filename,"rb"))==NULL){
            printf("File failed\n");
            exit(-1);
        }
        struct stat stats;
        stat(filename, &stats);

        //control start
        unsigned char fileSize_string[20];
        sprintf(fileSize_string,"%lx",stats.st_size);
        int fileSize_bytes = strlen(fileSize_string)/2 + strlen(fileSize_string)%2;
        control[0]=2;
        control[1]=0; //type: tamanho do ficheiro
        control[2]=fileSize_bytes;
        int length = 3;
        for(int i=fileSize_bytes-1;i>=0;i--){
            control[length]= stats.st_size >> (i*8);
            length++;
        }

        control[length]=1; //type: nome do ficheiro
        length++;
        control[length]=strlen(filename);
        length++;
        for(int i=0; i<strlen(filename); i++){
            control[length]=filename[i];
            length++;
        }
        printf("    Llwrite: sending control start.\n");
        if(llwrite(fd, control, length)<0){
            printf("Llwrite: failed to send control start.\n");
            printf("|------------------------------------------------------------------|\n");
            llclose(fd);
            exit(-1);
        }
        printf("    Llwrite: control start sent.\n");
        int total=0;
        int bytes;
        while(stats.st_size > total){
            bytes = fread(data+3, 1, MAX_PAYLOAD_SIZE-3, file);
            printf("    Llwrite: %d bytes fread\n", bytes);
            total+=bytes;
            data[0]=1; //data
            data[1]=bytes/256;
            data[2]=bytes%256;
            if(llwrite(fd, data, bytes+3)<0){
                printf("Llwrite: failed to send data.\n");
                printf("|------------------------------------------------------------------|\n");
                llclose(fd);
                exit(-1);
            }
            printf("    Llwrite: data sent.\n");
        }
        printf("    Llwrite: file read completed.\n");

        //control end
        control[0]=3;
        printf("    Llwrite: sending control end.\n");
        if(llwrite(fd, control, length)<0){
            printf("Llwrite: failed to send control end.\n");
            printf("|------------------------------------------------------------------|\n");
            llclose(fd);
            exit(-1);
        }
        printf("    Llwrite: control end sent.\n");

        fclose(file);
        printf("Llwrite: end.\n");
        printf("|------------------------------------------------------------------|\n");
    }
    //llread
    else if(connectionParameters.role==LlRx){ printf("Llread: start.\n");
        unsigned char data[MAX_PAYLOAD_SIZE];
        int bytes = llread(fd, data);
        unsigned int fileSize=0;
        if(data[0]==2){ printf("    Llread: read control start.\n");
            if(data[1]==0){
                unsigned char fileSizeString[data[2]];
                int j=0;
                for(int i= 3; i<data[2]+3; i++){
                    fileSizeString[j]=data[i];
                    j++;
                }
                fileSizeString[j] = '\0';
                for(int i=0; i<j; i++){
                  fileSize += (fileSizeString[i] << (8*(j-i-1)));  
                }
                
            }
            file = fopen(filename,"wb");
        }
        int size=0;
        while(size<=fileSize){
            if((bytes = llread(fd, data))<0){
                printf("llread failed\n");
                exit(-1);
            }
            //printf("    Llread: %d bytes llread\n", bytes);
            if(data[0]==3){ printf("    Llread: read control end.\n");
                break;
            }
            if(data[0]==1){ //printf("    Llread: write file.\n");
                int dataSize = 256*data[1] + data[2];
                if(dataSize+3!=bytes){
                    continue;
                }
                for(int i=3; i<dataSize+3; i++){
                   fputc(data[i], file); 
                }
                size+=dataSize;
            }
        }
        fclose(file);
        printf("Llread: end.\n");
        printf("|------------------------------------------------------------------|\n");
    }
    
   
    //llclose
    if(llclose(fd) < 0){
        printf("Close failed\n");
        exit(-1);
    }
    printf("Llclose: end.\n");
    printf("|------------------------------------------------------------------|\n");
}
