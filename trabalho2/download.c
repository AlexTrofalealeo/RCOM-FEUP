#include <stdio.h>
#include <stdlib.h>
#include <netdb.h>
#include <netinet/in.h>
#include<arpa/inet.h>
#include <unistd.h>
#include <sys/socket.h>

#define SERVER_PORT 6000
#define SERVER_ADDR "192.168.28.96"

typedef struct url {
    char host[100];
    char user[50];
    char password[50];
    char url_path[512];
    char filename[512];
} url;

int createSocketConnection(const char *ip, int port){
    int sockfd;
    struct sockaddr_in server_addr;

    /*server address handling*/
    bzero((char *) &server_addr, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(ip);    /*32 bit Internet address network byte ordered*/
    server_addr.sin_port = htons(port);        /*server TCP port must be network byte ordered */

    /*open a TCP socket*/
    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("socket()");
        exit(-1);
    }
    /*connect to the server*/
    if (connect(sockfd, (struct sockaddr *) &server_addr, sizeof(server_addr)) < 0) {
        perror("connect()");
        exit(-1);
    }

    return sockfd;
}

int readSocket(char *res, FILE *socket){
    int n1, n2, n3, spc;
    n1 = fgetc(socket);
    n2 = fgetc(socket);
    n3 = fgetc(socket);
    spc = fgetc(socket);
    if(n1==EOF || n2==EOF || n3==EOF || spc==EOF){
        return -1;
    }
    printf("> %s\n",fgets(res,512,socket));
    if(spc!=' '){
        while (res[3]!=' '){
            printf("> %s\n",fgets(res,512,socket));
            if(res==NULL) return -1;
        }
    }

    return (n1-'0')*100 + (n2-'0')*10 +(n3-'0');
}

int writeSocket(int sockfd, char *command){
    if (write(sockfd, command, strlen(command)) != strlen(command))
    {
        printf("Error: writing command to socket\n");
        return -1;
    }
    return 0;
}

int main(int argc, char *argv[]) {
    struct hostent *h;
    struct url url;
    char cmd[512];

    if (argc != 2) {
        fprintf(stderr, "Usage: download ftp://[<user>:<password>@]<host>/<url-path>\n");
        exit(-1);
    }
    sscanf(argv[1],"ftp://%s",cmd);

    size_t size=strlen(cmd);
    size_t s=strcspn(cmd,":");

    // existe user e password
    if(size>s){
        size_t x = strcspn(cmd,"@");

        if(!size>x){
            fprintf(stderr, "Usage: download ftp://[<user>:<password>@]<host>/<url-path>\n");
            exit(-1);
        }

        strncpy(url.user,cmd,s);
        url.user[s]='\0';
        strncpy(url.password,cmd+s+1,x-s-1);
        url.password[x-s-1]='\0';
        s=strcspn(cmd+x+1,"/");
        strncpy(url.host,cmd+x+1,s);
        url.host[s]='\0';
        strcpy(url.url_path,cmd+s+x+1);
    }
    else{
        s=strcspn(cmd,"/");
        strncpy(url.host,cmd,s);
        url.host[s]='\0';
        strcpy(url.url_path,cmd+s+1);
        strcpy(url.user,"anonymous");
        strcpy(url.password,"anonymous");
    }

    char *lastSlash = strrchr(url.url_path, '/');
    if (lastSlash != NULL) {
        strcpy(url.filename, lastSlash + 1);
    } else {
        strcpy(url.filename, url.url_path);
    }

    printf("Username: %s\n", url.user);
    printf("Password: %s\n", url.password);
    printf("Host: %s\n", url.host);
    printf("Path: %s\n", url.url_path);
    printf("Filename: %s\n", url.filename);

    if ((h = gethostbyname(url.host)) == NULL) {
        herror("gethostbyname()");
        exit(-1);
    }

    printf("Host name  : %s\n", h->h_name);
    char serverAddress[16];
    strcpy(serverAddress, inet_ntoa(*((struct in_addr *)h->h_addr)));
    printf("IP Address : %s\n\n", serverAddress);

    int sockfd=createSocketConnection(serverAddress,21);
    
    FILE *socket = fdopen(sockfd,"r");
    char res[512];
    char command[256];

    //---Read Command---//
    int code = readSocket(res,socket);

    if (code < 0){
        fprintf(stderr, "Error: reading from control connection\n");
        return -1;
    }
    else if (code != 220){
        fprintf(stderr, "Bad response from control connection\n");
        return -1;
    }

    //---Write Command---//
    sprintf(command,"user %s\n",url.user);
    printf("USER %s\n\n",url.user);
    if(writeSocket(sockfd,command)==-1){
        fprintf(stderr, "Error: writing to control connection\n");
        return -1;
    }

    //---Read Command---//
    code = readSocket(res,socket);

    if (code < 0){
        fprintf(stderr, "Error: reading from control connection\n");
        return -1;
    }
    else if (code != 230 && code != 331){
        fprintf(stderr, "Bad response from control connection\n");
        return -1;
    }

    //---Write Command---//
    sprintf(command,"pass %s\n",url.password);
    printf("PASS %s\n\n",url.password);
    if(writeSocket(sockfd,command)==-1){
        fprintf(stderr, "Error: writing to control connection\n");
        return -1;
    }

    //---Read Command---//
    code = readSocket(res,socket);

    if (code < 0){
        fprintf(stderr, "Error: reading from control connection\n");
        return -1;
    }
    else if (code != 230){
        fprintf(stderr, "Bad response from control connection\n");
        return -1;
    }

    //---Write Command---//
    sprintf(command,"pasv \n");
    printf("PASV\n\n");
    if(writeSocket(sockfd,command)==-1){
        fprintf(stderr, "Error: writing to control connection\n");
        return -1;
    }

    //---Read Command---//
    code = readSocket(res,socket);

    if (code < 0){
        fprintf(stderr, "Error: reading from control connection\n");
        return -1;
    }
    else if (code != 227){
        fprintf(stderr, "Bad response from control connection\n");
        return -1;
    }

    int ipAddress[4];
    int portAddress[2];
    sscanf(res,"Entering Passive Mode (%d,%d,%d,%d,%d,%d).", &ipAddress[0],&ipAddress[1],&ipAddress[2],&ipAddress[3],&portAddress[0],&portAddress[1]);
    char ip[16];
    sprintf(ip,"%d.%d.%d.%d",ipAddress[0],ipAddress[1],ipAddress[2],ipAddress[3]);
    int port = portAddress[0]*256 + portAddress[1];
    int sockfd2=createSocketConnection(ip,port);
    
    FILE *socketData = fdopen(sockfd2,"r");

    //---Write Command---//
    sprintf(command,"retr %s\n",url.url_path);
    printf("RETR %s\n\n",url.url_path);
    if(writeSocket(sockfd,command)==-1){
        fprintf(stderr, "Error: writing to control connection\n");
        return -1;
    }

    //---Read Command---//
    code = readSocket(res,socket);

    if (code < 0){
        fprintf(stderr, "Error: reading from control connection\n");
        return -1;
    }
    else if (code != 150){
        fprintf(stderr, "Bad response from control connection\n");
        return -1;
    }

    FILE *file = fopen(url.filename,"w");

    int bytes;
    unsigned char final[512];
    while((bytes=fread(final,1,512,socketData))>0){
        if(fwrite(final,1,bytes,file)<0){
            fprintf(stderr, "Error: writing to file\n");
        }
    }

    fclose(file);
    fclose(socketData);
    close(sockfd2);

    //---Write Command---//
    sprintf(command,"quit \r\n");
    printf("QUIT\n\n");
    if(writeSocket(sockfd,command)==-1){
        fprintf(stderr, "Error: writing to control connection\n");
        return -1;
    }

    //---Read Command---//
    code = readSocket(res,socket);

    if (code < 0){
        fprintf(stderr, "Error: reading from control connection\n");
        return -1;
    }
    else if (code != 226){
        fprintf(stderr, "Bad response from control connection\n");
        return -1;
    }

    fclose(socket);

    return 0;
}