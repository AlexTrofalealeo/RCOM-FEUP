CC = gcc
CFLAGS = -Wall

TARGET = download
FILES = pipe.txt ls-lR.gz Parrot-architect-5.3_amd64.iso timestamp.txt pub.txt

PIPE_PATH = ftp://rcom:rcom@netlab1.fe.up.pt/pipe.txt
DEBIAN_PATH = ftp://rcom:rcom@netlab1.fe.up.pt/debian/ls-lR.gz
PARROT_PATH = ftp://rcom:rcom@netlab1.fe.up.pt/pub/parrot/iso/testing/Parrot-architect-5.3_amd64.iso
TIMESTAMP_PATH = ftp://ftp.up.pt/pub/kodi/timestamp.txt
PUB_PATH = ftp://netlab1.fe.up.pt/pub.txt

all: $(TARGET)

$(TARGET): download.c
	$(CC) $(CFLAGS) -o $(TARGET) download.c

pipe: $(TARGET)
	./$(TARGET) $(PIPE_PATH)

debian: $(TARGET)
	./$(TARGET) $(DEBIAN_PATH)

parrot: $(TARGET)
	./$(TARGET) $(PARROT_PATH)

timestamp: $(TARGET)
	./$(TARGET) $(TIMESTAMP_PATH)

pub: $(TARGET)
	./$(TARGET) $(PUB_PATH)

clean:
	rm -f $(TARGET) $(FILES)