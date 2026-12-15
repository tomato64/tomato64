#!/bin/sh
export PATH=/bin:/usr/bin:/sbin:/usr/sbin:/home/root

set -uf
export LC_ALL=C
umask 077

die() { printf '%s\n' "$*" >&2; exit 2; }

usage() {
    cat <<EOF
Usage: $0 [-d=IP] [-i=IF] [-l=N] [-u=N] [-p=N] [-v] [-h]

  -d=IP  target IPv4 address         (default 8.8.8.8)
  -i=IF  exit interface, e.g. wg0    (default: routing decides)
  -l=N   lowest packet size, >= 68   (default 1200)
  -u=N   upper packet size           (default 1500)
  -p=N   pings per size              (default 2)
  -v     show probe details
  -h     show this help

The leading dash is optional, and a bare IP is taken as -d.
Prints the largest packet size that passes without fragmentation.
EOF
}

dst=8.8.8.8 dev= min=1200 max=1500 tries=2 verbose=0 alive=0
while [ "$#" -gt 0 ]; do
	case ${1#-} in
		d=*) dst=${1#*=} ;;
		i=*) dev=${1#*=} ;;
		l=*) min=${1#*=} ;;
		u=*) max=${1#*=} ;;
		p=*) tries=${1#*=} ;;
		v)   verbose=1 ;;
		h)   usage; exit 0 ;;
		*.*.*.*) dst=$1 ;;
		*)   usage >&2; exit 2 ;;
	esac
	shift
done

for n in "$min" "$max" "$tries"; do
	case $n in ''|0*|*[!0-9]*) die 'Use positive decimal integers.' ;; esac
done
[ "$min" -ge 68 ] && [ "$min" -le "$max" ] && [ "$max" -le 65535 ] &&
	[ "$tries" -le 2147483647 ] || die 'Invalid size range or attempt count.'

if [ -n "$dev" ]; then
	[ -d "/sys/class/net/$dev" ] || die 'Unknown interface.'
	src=$dev sel="-o $dev" ips=$dst
else
	src=$(nvram get lan_ipaddr) || die 'Cannot read LAN address.'
	sel="-s $src" ips="$src
$dst"
fi
printf '%s\n' "$ips" | awk -F. '
	NF!=4 || $1+0<1 || $1+0>223 { bad=1 }
	{
		for (i=1; i<=NF; i++)
			if ($i !~ /^(0|[1-9][0-9]?[0-9]?)$/ || $i+0>255) bad=1
	}
	END { exit bad }
' || die 'Use numeric unicast IPv4 addresses.'

frags() {
	awk '$1=="Ip:" && !header++ {
		for (i=2; i<=NF; i++)
			if ($i ~ /^Frag(OKs|Fails|Creates)$/) col[++n]=i
		next
	}
	$1=="Ip:" && n==3 {
		for (i=1; i<=n; i++) if ($(col[i]) !~ /^[0-9]+$/) exit 1
		print $(col[1]), $(col[2]), $(col[3]); ok=1; exit
	}
	END { exit !ok }' /proc/net/snmp
}

tag=mtu-$$
dir=/tmp/$tag
mkdir "$dir" || die 'Cannot create the probe directory.'
jobs=

rule() {
	iptables -t mangle "$1" POSTROUTING $sel -d "$dst" -p icmp --icmp-type echo-request -j LOG --log-level 7 --log-prefix "$tag O "
}

cleanup() {
	for pid in $jobs; do kill "$pid" 2>/dev/null; done
	for pid in $jobs; do wait "$pid" 2>/dev/null; done
	rule -D 2>/dev/null
	(set +f; rm -f "$dir"/p.*)
	rmdir "$dir"
}
trap cleanup 0
trap 'exit 2' 1 2 15
rule -I || die 'Cannot install firewall log rule. Run as root.'

probe() {
	size=$1
	before=$(frags) || die 'Cannot read kernel fragmentation counters.'
	i=1
	while [ "$i" -le "$tries" ]; do
		(exec /bin/busybox ping -c 1 -W 1 -w 2 -I "$src" -s "$((size - 28))" "$dst") >"$dir/p.$i" 2>&1 &
		jobs="$jobs $!"
		i=$((i + 1))
	done

	i=1 replies=
	for pid in $jobs; do
		if wait "$pid" && awk -v n="$((size - 20))" -v peer="$dst:" '
			$1==n && $2=="bytes" && $3=="from" && $4==peer && $5=="seq=0" { ok=1 }
			END { exit !ok }' "$dir/p.$i"; then
			replies="$replies $((pid % 65536))"
		fi
		jobs=${jobs#" $pid"}
		i=$((i + 1))
	done
	[ -n "$replies" ] && alive=1

	after=$(frags) || die 'Cannot read kernel fragmentation counters.'
	if [ "$verbose" -eq 1 ]; then
		printf 'size=%s reply_ids=[%s] frag=[%s]=>[%s]\n' "$size" "$replies" "$before" "$after" >&2
	fi
	[ -n "$replies" ] && [ "$before" = "$after" ] || return 1

	log=$(dmesg) || die 'Cannot read the kernel log.'
	printf '%s\n' "$log" | awk -v tag="$tag O " -v ids="$replies " -v n="$size" '
		index($0,tag) && / DF / && !/ MF | FRAG:/ &&
		index($0," LEN=" n " ") &&
		match($0,/PROTO=ICMP TYPE=8 CODE=0 ID=[0-9]+ SEQ=0( |$)/) {
			id=substr($0,RSTART+28)
			sub(/ .*/,"",id)
			if (index(ids," " id " ")) ok=1
		}
		END { exit !ok }'
}

if probe "$max"; then
	printf '%s\n' "$max"
	exit 0
fi

[ "$min" -lt "$max" ] && probe "$min" || {
	[ "$alive" -eq 1 ] && die 'Replies received, but none unfragmented; try a lower -l.'
	die "No reply from $dst; check reachability (or -l is above the path MTU)."
}
lo=$min
hi=$((max - 1))
while [ "$lo" -lt "$hi" ]; do
	mid=$((lo + (hi - lo + 1) / 2))
	if probe "$mid"; then lo=$mid; else hi=$((mid - 1)); fi
done
printf '%s\n' "$lo"
