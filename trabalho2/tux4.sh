#1
systemctl restart networking
ifconfig eth0 up
ifconfig eth0 192.168.40.254/24
route add -net 192.168.40.0/24 gw 192.168.40.1
#3
ifconfig eth1 up
ifconfig eth1 192.168.41.253
route add -net 192.168.41.0/24 gw 192.168.41.1
sysctl net.ipv4.ip_forward=1
sysctl net.ipv4.icmp_echo_ignore_broadcasts=0
#4
route add default gw 192.168.41.254
#5
echo $'search nameserver 172.16.2.1' > /etc/resolv.conf