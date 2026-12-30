#!/bin/sh
# Sonix CarPlay: the V1's own WPA2 network for the local audio page.
# No stock file is edited. No NAT, no bridge, no gateway, no DNS: the phone
# keeps its mobile data for everything else.
#   sonix-ap.sh start   -> prints AP_READY or an error code
#   sonix-ap.sh stop    -> prints STOPPED (sonix_player then cycles Wi-Fi)
#   sonix-ap.sh status  -> AP_READY / INACTIVE
#   sonix-ap.sh info    -> SSID line, key line
umask 077
D=/tmp/sonix-ap
K=/data/sonix-ap.key
H=${SONIX_HOSTAPD:-/usr/bin/sonix-hostapd}
SSID=Sonix-V1
IP=192.168.77.1
C=/var/run/wpa_supplicant
say() { printf '%s\n' "$*"; }
cli() { wpa_cli -p "$C" -i wlan0 "$@" 2>/dev/null; }
pidalive() { [ -s "$1" ] && kill -0 "$(cat "$1")" 2>/dev/null; }

key() {
	if [ ! -s "$K" ]; then
		k=$(hexdump -n 6 -e '1/1 "%02x"' /dev/urandom)
		[ "${#k}" = 12 ] || return 1
		echo "$k" >"$K.new" && mv "$K.new" "$K" && sync
	fi
	cat "$K"
}

stop_pid() {
	[ -s "$1" ] || return 0
	p=$(cat "$1")
	kill "$p" 2>/dev/null
	n=0
	while kill -0 "$p" 2>/dev/null && [ "$n" -lt 6 ]; do n=$((n+1)); sleep 1; done
	kill -KILL "$p" 2>/dev/null
	rm -f "$1"
}

do_stop() {
	stop_pid "$D/dhcp.pid"
	stop_pid "$D/ap.pid"
	ip addr del "$IP/24" dev wlan0 2>/dev/null
	rm -f "$D/ap.conf" "$D/dhcp.conf" "$D/leases" "$D/ready"
}

fail() { say "$1"; do_stop; exit 1; }

case "${1:-status}" in
status)
	if [ -f "$D/ready" ] && pidalive "$D/ap.pid" && pidalive "$D/dhcp.pid"; then say AP_READY; else say INACTIVE; fi
	exit 0;;
info)
	psk=$(key) || exit 1
	say "$SSID"; say "Sonix$psk"; exit 0;;
stop)
	do_stop; say STOPPED; exit 0;;
start) ;;
*) say BAD_ARGUMENT; exit 1;;
esac

[ "$(id -u)" = 0 ] || { say ROOT_REQUIRED; exit 1; }
[ -x "$H" ] && [ -x /usr/sbin/udhcpd ] || { say TOOLS_MISSING; exit 1; }
[ -d /sys/class/net/wlan0 ] || { say NO_WIFI; exit 1; }
[ "$(cat /proc/sys/net/ipv4/ip_forward 2>/dev/null)" = 1 ] && { say FORWARDING_ENABLED; exit 1; }
mkdir -p "$D"
if [ -f "$D/ready" ] && pidalive "$D/ap.pid"; then say AP_READY; exit 0; fi
do_stop
psk=$(key) || { say KEY_ERROR; exit 1; }

# Station off: wpa_supplicant and the DHCP client let go of wlan0.
if [ -n "$(pidof wpa_supplicant)" ]; then
	cli terminate >/dev/null
	n=0
	while [ -n "$(pidof wpa_supplicant)" ] && [ "$n" -lt 6 ]; do n=$((n+1)); sleep 1; done
	[ -n "$(pidof wpa_supplicant)" ] && killall wpa_supplicant 2>/dev/null && sleep 1
fi
killall udhcpc 2>/dev/null
ip -4 addr flush dev wlan0 2>/dev/null
ip route show | grep '^default .*dev wlan0' >/dev/null && ip route del default dev wlan0 2>/dev/null
ifconfig wlan0 up

cat >"$D/ap.conf" <<CFG
interface=wlan0
driver=nl80211
ssid=$SSID
hw_mode=g
channel=6
ieee80211n=0
auth_algs=1
wpa=2
wpa_key_mgmt=WPA-PSK
rsn_pairwise=CCMP
wpa_passphrase=Sonix$psk
max_num_sta=2
ap_max_inactivity=3600
disassoc_low_ack=0
CFG
unset psk

: >"$D/ap.log"
"$H" "$D/ap.conf" >"$D/ap.log" 2>&1 </dev/null &
echo $! >"$D/ap.pid"
n=0
while ! grep -q 'AP-ENABLED' "$D/ap.log"; do
	pidalive "$D/ap.pid" || fail AP_FAILED
	n=$((n+1)); [ "$n" -le 20 ] || fail AP_TIMEOUT
	sleep 1
done

ip addr add "$IP/24" dev wlan0 || fail ADDRESS_FAILED

cat >"$D/dhcp.conf" <<CFG
interface wlan0
start 192.168.77.10
end 192.168.77.20
max_leases 10
lease_file $D/leases
opt subnet 255.255.255.0
opt lease 86400
CFG
: >"$D/leases"
/usr/sbin/udhcpd -f "$D/dhcp.conf" </dev/null >/dev/null 2>&1 &
echo $! >"$D/dhcp.pid"
sleep 1
pidalive "$D/dhcp.pid" || fail DHCP_FAILED
touch "$D/ready"
say AP_READY
exit 0
