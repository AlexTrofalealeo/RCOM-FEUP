# RCOM (Redes de Computadores) 2023/2024

> This repository contains the practical assignments for the **`Computer Networks (RCOM)`** course in the **`Bachelor in Informatics and Computing Engineering (LEIC)`** at **`FEUP (Faculdade de Engenharia da Universidade do Porto)`**, academic year 2023/2024.

## Students

* **Alexandre Santos**
* **Miguel Montes**

## Projects

### [T1 - Serial Port Data Link Protocol](./trabalho1)

Implementation of a reliable data link layer protocol for serial port communication (RS-232), based on the HDLC (High-Level Data Link Control) frame structure.

**Key Concepts & Features:**
- **Frame Structure**: HDLC-like framing with FLAG (0x7E), Address (A), Control (C), BCC (Block Check Character), and byte stuffing (0x7D escape)
- **Connection Management**: `llopen`/`llclose` with SET/DISC/UA handshake and retransmission timers
- **Flow Control**: Stop-and-Wait ARQ with alternating sequence numbers (Ns = 0/1) for information frames
- **Error Control**: 
  - BCC1 (header checksum) and BCC2 (frame checksum)
  - Positive Acknowledgment (RR - Receive Ready) and Negative Acknowledgment (REJ - Reject)
  - Duplicate detection via sequence numbers
- **Byte Stuffing**: Escaping FLAG (0x7E → 0x7D 0x5E) and ESC (0x7D → 0x7D 0x5D) in payload
- **Roles**: Transmitter (LlTx) and Receiver (LlRx) with asymmetric state machines
- **Virtual Cable**: Test environment simulator (`cable.c`) for cable disconnection and noise injection

**Technologies:**
- C (POSIX)
- Serial port programming (termios, non-canonical mode)
- Signal handling (SIGALRM for timeout/retransmission)
- State machine implementation

**Building & Running:**
```bash
cd trabalho1
make
# Start virtual cable (in separate terminal)
sudo ./bin/cable_app
# Run receiver
./bin/main /dev/ttyS11 rx penguin-received.gif
# Run transmitter
./bin/main /dev/ttyS10 tx penguin.gif
# Verify
diff -s penguin.gif penguin-received.gif
```

---

### [T2 - FTP Client & Network Configuration](./trabalho2)

Two-part project: (1) Implementation of an FTP client supporting passive mode downloads, and (2) Network configuration scripts for a multi-subnet topology using Linux routing and MikroTik RouterOS.

**Part 1: FTP Client (`download.c`)**

A command-line FTP client that downloads files from an FTP server using passive mode (PASV).

**Features:**
- **URL Parsing**: Parses `ftp://[user:password@]host/path` format with support for anonymous login
- **DNS Resolution**: Uses `gethostbyname()` to resolve hostnames
- **Control Connection**: TCP connection to port 21, handles FTP command/response protocol
- **Authentication**: USER/PASS commands with 331/230 response handling
- **Passive Mode (PASV)**: Parses server response (227) to extract data connection IP/port
- **Data Connection**: Separate TCP connection for file transfer (RETR command)
- **File Download**: Streams data from data connection to local file
- **Graceful Close**: QUIT command with 226 transfer complete verification

**Supported FTP Commands:**
- `USER` / `PASS` - Authentication
- `PASV` - Enter passive mode
- `RETR` - Retrieve file
- `QUIT` - Close connection

**Building & Running:**
```bash
cd trabalho2
make
./download ftp://rcom:rcom@netlab1.fe.up.pt/pipe.txt
# Or use Makefile targets:
make pipe      # Download pipe.txt
make debian    # Download ls-lR.gz
make parrot    # Download Parrot ISO
make timestamp # Download timestamp.txt
make pub       # Download pub.txt
```

---

**Part 2: Network Topology Configuration**

Shell scripts to configure a network topology with multiple subnets, Linux hosts, a Linux router, and a MikroTik switch.

**Topology:**
```
[NetLab] 172.16.2.0/24
    |
[Router] 172.16.2.49/24 (ether1) ── 192.168.41.254/24 (ether2)
    |                                    |
[Switch] bridges VLANs 40/41           [Tux2] 192.168.41.1/24
    |                                    |
[PC] 192.168.40.0/24                  [Tux3] 192.168.40.0/24
```

**Scripts:**
- **`router.sh`** (MikroTik RouterOS):
  - Interface IP assignment (ether1: 172.16.2.49/24, ether2: 192.168.41.254/24)
  - Default route via 172.16.2.254 (NetLab gateway)
  - Static route to 192.168.40.0/24 via 192.168.41.253 (Tux2)

- **`switch.sh`** (MikroTik RouterOS):
  - Bridge configuration: `bridge40` (VLAN 40), `bridge41` (VLAN 41)
  - Port assignments: ether22/ether24 → bridge40, ether10/ether20/ether2 → bridge41

- **`tux2.sh`** (Linux host - Router/Gateway for 192.168.40.0/24):
  - Interface config: eth0 = 192.168.41.1/24
  - Routes: 192.168.41.0/24 via 192.168.41.253, 192.168.40.0/24 via 192.168.41.253
  - Default gateway: 192.168.41.254 (MikroTik router)
  - ICMP redirect acceptance disabled
  - DNS: nameserver 172.16.2.1

- **`tux3.sh`** (Linux host - Client in 192.168.40.0/24):
  - Similar configuration for client-side routing

**Concepts Applied:**
- IP subnetting and CIDR notation
- Static routing and default gateways
- VLAN bridging on MikroTik RouterOS
- Linux network interface configuration (`ifconfig`, `route`, `sysctl`)
- DNS resolution configuration (`/etc/resolv.conf`)

## Repository Structure

```
rcom-final/
├── trabalho1/           # Serial port data link protocol
│   ├── src/
│   │   ├── link_layer.c     # Link layer implementation (HDLC, ARQ, stuffing)
│   │   └── application_layer.c  # Application layer (file transfer with control frames)
│   ├── include/
│   │   ├── link_layer.h     # Link layer API (provided)
│   │   └── application_layer.h
│   ├── cable/
│   │   └── cable.c          # Virtual cable simulator
│   ├── main.c               # Main entry point (provided)
│   ├── Makefile
│   ├── penguin.gif          # Test file
│   └── README.txt
├── trabalho2/           # FTP client & network config
│   ├── download.c         # FTP client implementation
│   ├── Makefile
│   ├── router.sh          # MikroTik router configuration
│   ├── switch.sh          # MikroTik switch/bridge configuration
│   ├── tux2.sh            # Linux router host config
│   ├── tux3.sh            # Linux client host config
│   ├── tux4.sh            # Additional host config
│   ├── getip.c            # IP resolution utility
│   ├── clientTCP.c        # TCP client example
│   ├── pipe.txt           # Test files
│   ├── rfc959-FTP.txt     # FTP RFC reference
│   └── report.pdf         # Project report
└── README.md
```