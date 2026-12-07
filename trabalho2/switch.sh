#2
/system reset-configuration
y
admin
[blank]
/interface bridge add name=bridge40
/interface bridge add name=bridge41
/interface bridge port remove [find interface=ether10]
/interface bridge port remove [find interface=ether22]
/interface bridge port remove [find interface=ether24]
/interface bridge port add bridge=bridge40 interface=ether22
/interface bridge port add bridge=bridge40 interface=ether24
/interface bridge port add bridge=bridge41 interface=ether10
#3
/interface bridge port remove [find interface=ether20]
/interface bridge port add bridge=bridge41 interface=ether20
#4
/interface bridge port remove [find interface=ether2]
/interface bridge port add bridge=bridge41 interface=ether2