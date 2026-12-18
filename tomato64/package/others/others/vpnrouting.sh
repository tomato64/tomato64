#!/bin/sh
export PATH=/bin:/usr/bin:/sbin:/usr/sbin:/home/root
#
# VPN Client selective routing up down script
#
# Copyright by pedro 2019 - 2026
# https://freshtomato.org/
#


. nvram_ops
. simple_lock_unlock.sh

PID=$$
IFACE=$dev
SERVICE=$(echo $dev | sed 's/\(tun\|tap\)1/client/;s/\(tun\|tap\)2/server/')
NVSERV=${SERVICE:0:1}${SERVICE: -1}
FIREWALL_ROUTING="/etc/openvpn/fw/$SERVICE-fw-routing.sh"
DNSMASQ_IPSET="/etc/dnsmasq.ipset"
RESTART_DNSMASQ=0
RESTART_FW=0
ADD_TO_DNSMASQ=0
FWMARK="0"
MARK="0"
DOMAINS=""
CID="${dev:4:1}"
ENV_VARS="/tmp/env_vars_${CID}"
LOGI="logger -t openvpn-vpnrouting.sh[$PID][$IFACE]"
LOGE="logger -p ERROR -t openvpn-vpnrouting.sh[$PID][$IFACE]"
LOGW="logger -p WARN -t openvpn-vpnrouting.sh[$PID][$IFACE]"
[ -d /etc/openvpn/fw ] || mkdir -m 0700 "/etc/openvpn/fw"


update_dnsmasq_ipset() {
	[ ! -f "$DNSMASQ_IPSET" ] && touch $DNSMASQ_IPSET

	if [ "$ADD_TO_DNSMASQ" -eq 1 ]; then
		for DOMAIN in $DOMAINS; do
			if grep -q "^ipset=/${DOMAIN}/" "$DNSMASQ_IPSET"; then
				sed -i "\#^ipset=/${DOMAIN}/#{
					/${MARK}/! s|\$|,${MARK}|
					}" "$DNSMASQ_IPSET"
			else
				echo "ipset=/${DOMAIN}/${MARK}" >> "$DNSMASQ_IPSET"
			fi
		done
	else
		sed -i "s/${MARK},//g; s/,$MARK//g; s/\/,/\//g; s/,$//g; /${MARK}/d; /^ipset=\/[^/][^/]*\/$/d" "$DNSMASQ_IPSET"
	fi
}

# utility function for retrieving environment variable values
env_get() {
	grep -Em1 "^$1=" $ENV_VARS | cut -d = -f2
}

valid_route_value() {
	case "$1" in
		1) echo "$2" | grep -Eq '^[0-9./-]+$' ;;
		2) echo "$2" | grep -Eq '^[0-9./]+$' ;;
		3) echo "$2" | grep -Eq '^[A-Za-z0-9._-]+$' ;;
		*) return 1 ;;
	esac
}

find_iface() {
	# These FWMARKs were intentionally picked to avoid overwriting
	# marks set by QoS. See qos.c
	if [ "$SERVICE" = "client1" ]; then
		FWMARK="2304" # 0x900
	elif [ "$SERVICE" = "client2" ]; then
		FWMARK="2560" # 0xA00
# BCMARM-BEGIN
	elif [ "$SERVICE" = "client3" ]; then
		FWMARK="2816" # 0xB00
# BCMARM-END
	else
		$LOGW "interface not found!"
		exit 0
	fi

	MARK="vpnrouting$FWMARK"
	PIDFILE="/var/run/vpnrouting$FWMARK.pid"
	LOCKFILE="/var/lock/vpnrouting$FWMARK.lock"
}

stopRouting() {
	$LOGI "clean-up routing"

	ip route flush table $FWMARK
	ip route flush cache
	ip rule del fwmark $FWMARK/0xf00 table $FWMARK

	[ -f "$FIREWALL_ROUTING" ] && {
		simple_lock
		sed -i -e "s/-I/-D/g; s/-A/-D/g" "$FIREWALL_ROUTING" &>/dev/null
		$FIREWALL_ROUTING &>/dev/null
		rm -f $FIREWALL_ROUTING &>/dev/null
		simple_unlock
	}
# BCMARM-BEGIN
	ipset destroy vpnrouting$FWMARK &>/dev/null
# BCMARM-END
# BCMARMNO-BEGIN
	ipset --destroy vpnrouting$FWMARK &>/dev/null
# BCMARMNO-END
	[ -f "$DNSMASQ_IPSET" ] && {
		if grep -q "/vpnrouting$FWMARK" "$DNSMASQ_IPSET"; then
			ADD_TO_DNSMASQ=0
			update_dnsmasq_ipset
			# ipset was used on this client so dnsmasq restart is needed
			RESTART_DNSMASQ=1
		fi
	}
}

startRouting() {
	local i VAL1 VAL2 VAL3 ROUTE PRIO

	stopRouting

	$LOGI "starting routing policy for openvpn-$SERVICE - Interface $IFACE - Table $FWMARK - Mode $VPN_REDIR"

# TOMATO64-REMOVE-BEGIN
	# strict - copy routes from main routing table only for this interface
	[ "$VPN_REDIR" -eq 3 ] && \
		ip route show table main dev $IFACE | grep -Ev 'proto (mdu|mwwatchdog|98|99)([[:space:]]|$)' | while read ROUTE; do
			ip route add table $FWMARK $ROUTE dev $IFACE
		done

	# standard - copy routes from main routing table (exclude vpns and all unneeded routes)
	[ "$VPN_REDIR" -eq 2 ] && \
		ip route show table main | grep -Ev 'wg0|wg1|wg2|tun11|tun12|tun13|^default |^0.0.0.0/1 |^128.0.0.0/1 |proto (mdu|mwwatchdog|98|99)([[:space:]]|$)' | while read ROUTE; do
			ip route add table $FWMARK $ROUTE
		done
# TOMATO64-REMOVE-END
# TOMATO64-BEGIN
	# "ip route show" prints status flags (e.g. "linkdown" on an idle docker0)
	# that "ip route add" rejects, so the route would be skipped: drop them.
	# Applied twice because adjacent flags share the separating blank.
	RTFLAGS="s/[[:space:]](linkdown|dead|pervasive|offload|trap|notify|unresolved|rt_offload|rt_trap|rt_offload_failed)([[:space:]]|\$)/ /g"

	# strict - copy routes from main routing table only for this interface
	[ "$VPN_REDIR" -eq 3 ] && \
		ip route show table main dev $IFACE | grep -Ev 'proto (mdu|mwwatchdog|98|99)([[:space:]]|$)' | sed -E -e "$RTFLAGS" -e "$RTFLAGS" | while read ROUTE; do
			ip route add table $FWMARK $ROUTE dev $IFACE
		done

	# standard - copy routes from main routing table (exclude vpns and all unneeded routes)
	[ "$VPN_REDIR" -eq 2 ] && \
		ip route show table main | grep -Ev 'wg0|wg1|wg2|tun11|tun12|tun13|^default |^0.0.0.0/1 |^128.0.0.0/1 |proto (mdu|mwwatchdog|98|99)([[:space:]]|$)' | sed -E -e "$RTFLAGS" -e "$RTFLAGS" | while read ROUTE; do
			ip route add table $FWMARK $ROUTE
		done
# TOMATO64-END

	# test for presence of vpn gateway override in main routing table
	if ip route | grep -q "^0\.0\.0\.0/1 .*$(env_get dev)"; then
		# add WAN as default gateway to alternate routing table
		ip route add default via $(env_get route_net_gateway) table $FWMARK dev $IFACE
	else
		# add VPN as default gateway to alternate routing table
		ip route add default via $(env_get route_vpn_gateway) table $FWMARK dev $IFACE
	fi

	PRIO=$(NG vpn"$NVSERV"_prio)
	[ -z "$PRIO" ] && PRIO=$((CID+89)) # default: 90, 91, 92 ...
	ip rule add fwmark $FWMARK/0xf00 table $FWMARK priority $PRIO

# BCMARM-BEGIN
	ipset create vpnrouting$FWMARK hash:ip
# BCMARM-END
# BCMARMNO-BEGIN
	ipset --create vpnrouting$FWMARK iphash
# BCMARMNO-END

	echo "#!/bin/sh" > $FIREWALL_ROUTING # new routing file
# BCMARM-BEGIN
	echo "iptables -t mangle -A PREROUTING -m set --match-set vpnrouting$FWMARK dst,src -j MARK --set-mark $FWMARK/0xf00" >> $FIREWALL_ROUTING
# BCMARM-END
# BCMARMNO-BEGIN
	echo "iptables -t mangle -A PREROUTING -m set --set vpnrouting$FWMARK dst,src -j MARK --set-mark $FWMARK/0xf00" >> $FIREWALL_ROUTING
# BCMARMNO-END

	# example of routing_val: 1<2<8.8.8.8<1>1<1<1.2.3.4<0>1<3<domain.com<0> (enabled<type<domain_or_IP<kill_switch>)
	for i in $(echo "$(NG vpn"$NVSERV"_routing_val)" | tr ">" "\n"); do
		VAL1=$(echo "$i" | cut -d "<" -f1)
		VAL2=$(echo "$i" | cut -d "<" -f2)
		VAL3=$(echo "$i" | cut -d "<" -f3)

		# only if rule is enabled
		[ "$VAL1" -eq 1 ] && {
			if ! valid_route_value "$VAL2" "$VAL3"; then
				$LOGW "invalid routing value for type $VAL2, skipping"
				continue
			fi

			case "$VAL2" in
				1)	# from source
					$LOGI "type: $VAL2 - add '$VAL3'"
					if echo "$VAL3" | grep -q -- "-"; then # range
						echo "iptables -t mangle -A PREROUTING -m iprange --src-range $VAL3 -j MARK --set-mark $FWMARK/0xf00" >> $FIREWALL_ROUTING
					else
						echo "iptables -t mangle -A PREROUTING -s $VAL3 -j MARK --set-mark $FWMARK/0xf00" >> $FIREWALL_ROUTING
					fi
				;;
				2)	# to destination
					$LOGI "type: $VAL2 - add '$VAL3'"
					echo "iptables -t mangle -A PREROUTING -d $VAL3 -j MARK --set-mark $FWMARK/0xf00" >> $FIREWALL_ROUTING
				;;
				3)	# to domain
					$LOGI "type: $VAL2 - add '$VAL3'"
					DOMAINS="$DOMAINS $VAL3"
					RESTART_DNSMASQ=1
				;;
				*) continue ;;
			esac
		}
	done

	[ -n "$DOMAINS" ] && {
		ADD_TO_DNSMASQ=1
		update_dnsmasq_ipset
	}

	chmod 700 $FIREWALL_ROUTING
	RESTART_FW=1

	$LOGI "completed routing policy configuration for openvpn-$SERVICE"
}

checkRestart() {
	[ "$RESTART_DNSMASQ" -eq 1 ] && service dnsmasq restart
	[ "$RESTART_FW" -eq 1 ] && service firewall restart
}

cleanupPid() {
	# Only the lock owner may remove its diagnostic PID file
	[ "$(cat "$PIDFILE" 2>/dev/null)" = "$PID" ] && rm -f "$PIDFILE"
}

checkPid() {
	local waited=0

	# A newer OpenVPN up/down event must not SIGKILL an older one halfway
	# through route/ipset/DNS changes. Queue events under this per-client lock
	exec 9>"$LOCKFILE" || {
		$LOGE "could not open routing lock: $LOCKFILE"
		exit 1
	}
	until flock -n 9; do
		waited=$((waited + 1))
		if [ "$waited" -ge 60 ]; then
			$LOGE "routing lock busy for 60 seconds: $LOCKFILE"
			exit 1
		fi
		sleep 1
	done

	printf '%s\n' "$PID" > "$PIDFILE" || {
		$LOGE "could not create PID file"
		exit 1
	}
	trap 'cleanupPid' EXIT
}


###################################################


find_iface
checkPid
VPN_REDIR=$(NG vpn"$NVSERV"_rgw)

[ "$script_type" = "route-up" -a "$VPN_REDIR" -lt 2 ] && {
	$LOGW "skipping, $SERVICE not in routing policy mode"
	exit 0
}

[ "$script_type" = "route-pre-down" ] && {
	stopRouting
	checkRestart
	rm -f $ENV_VARS
}

[ "$script_type" = "route-up" ] && {
	# make environment variables persistent across openvpn events
	env > $ENV_VARS
	startRouting
	checkRestart
}

ip route flush cache


exit 0
