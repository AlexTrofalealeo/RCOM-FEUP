#4
/ip address add address=172.16.2.49/24 interface=ether1
/ip address add address=192.168.41.254/24 interface=ether2
/ip route add dst-address=0.0.0.0/0 gateway=172.16.2.254
/ip route add dst-address=192.168.40.0/24 gateway=192.168.41.253
