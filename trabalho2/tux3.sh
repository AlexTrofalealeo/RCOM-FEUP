#1
systemctl restart networking
ifconfig eth0 up
ifconfig eth0 192.168.40.1/24
route add -net 192.168.40.0/24 gw 192.168.40.254
#3
route add -net 192.168.41.0/24 gw 192.168.40.254
#4
route add default gw 192.168.40.254
#5
echo $'search nameserver 172.16.2.1' > /etc/resolv.conf