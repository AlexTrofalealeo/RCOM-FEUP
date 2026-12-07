#2
systemctl restart networking
ifconfig eth0 up
ifconfig eth0 192.168.41.1/24
#3
route add -net 192.168.41.0/24 gw 192.168.41.253
route add -net 192.168.40.0/24 gw 192.168.41.253
#4
route add default gw 192.168.41.254
sysctl net.ipv4.conf.eth0.accept_redirects=0
sysctl net.ipv4.conf.all.accept_redirects=0
#5
echo $'search nameserver 172.16.2.1' > /etc/resolv.conf