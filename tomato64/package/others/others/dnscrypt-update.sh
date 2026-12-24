#!/bin/sh
#
# Copyright (C) 2026 pedro
# https://freshtomato.org/
#
# Usage: dnscrypt-update.sh [--force]  (--force bypasses only the daily interval)
#

export PATH=/bin:/usr/bin:/sbin:/usr/sbin:/home/root
export LC_ALL=C
umask 077
tag=dnscrypt-update
url=https://raw.githubusercontent.com/DNSCrypt/dnscrypt-resolvers/master/v1/dnscrypt-resolvers.csv
base=/etc/dnscrypt-resolvers.csv
alt=/etc/dnscrypt-resolvers-alt.csv
dir=/tmp/dnscrypt
list=./dnscrypt-resolvers.csv

fail() {
	logger -t "$tag" "$1"
	exit 1
}

enabled() {
	[ ! -e "$alt" ] && [ "$(nvram get dnscrypt_proxy)" = 1 ] &&
	[ "$(nvram get dnscrypt_update)" = 1 ] && [ "$(nvram get dnscrypt_manual)" != 1 ] &&
	[ "$(nvram get g_upgrade)" != 1 ]
}

enabled || exit 0
mkdir -p "$dir" && cd -P "$dir" && [ "$PWD" = "$dir" ] && [ -O . ] && chmod 0700 . ||
	fail "Cannot secure $dir"
exec 9>"$list.lock" || exit 1
flock -n 9 || exit 0
now=$(date +%s) || exit 1
last=0
published=0
[ ! -s "$list" ] || base=$list
if [ -s "$base" ] && [ -s "$list.state" ]; then
	read -r last published < "$list.state" || exit 1
	if [ "$1" != --force ] && [ "$now" -ge "$last" ] && [ "$((now - last))" -lt 86400 ]; then
		exit 0
	fi
fi

resolver=$(nvram get dnscrypt_resolver)
saved=$(nvram get dnscrypt_resolver_data)
[ -n "$resolver" ] || fail "No resolver selected"
trap 'rm -f "$list.prev" "$list.raw" "$list.sig" "$list.new" "$list.tmp"' EXIT
trap 'exit 1' HUP INT TERM

# Small images may omit the CA bundle. Always authenticate the raw file
# and publication time against the embedded DNSCrypt signing key.
ca=/etc/ssl/certs/ca-certificates.crt
set --
# STUBBY-BEGIN
# rom/Makefile installs the CA bundle with Stubby.
export SSL_CERT_FILE="$ca"
# STUBBY-END
[ -s "$ca" ] || set -- --no-check-certificate
(ulimit -f 8 && wget -q -T 25 "$@" -O "$list.sig" "$url.minisig") ||
	fail "Signature download failed"

# Only trust a signature retained after successful verification. Both
# installed CSVs are normalized, so neither can be verified as raw input.
known=$base.minisig
previous=0
if [ -s "$known" ]; then
	previous=$(awk 'NR == 3 && $1 == "trusted" && $2 == "comment:" && $3 ~ /^timestamp:[0-9]+$/ { print substr($3, 11) }' "$known")
	[ "${previous:-0}" -le "$published" ] || published=$previous
fi
if [ -s "$base" ] && [ "${previous:-0}" -gt 0 ] && cmp -s "$list.sig" "$known"; then
	candidate=$base
	stamp=$previous
else
	candidate=$list.new
	(ulimit -f 1024 && wget -q -T 25 "$@" -O "$list.raw" "$url") ||
		fail "Resolver list download failed"
	stamp=$(dnscrypt-proxy --verify-resolvers "$list.raw" "$list.sig") ||
		fail "Invalid resolver list signature"
fi
[ "$stamp" -ge "$published" ] && [ "$stamp" -le "$((now + 3600))" ] &&
[ "$stamp" -ge "$((now - 7776000))" ] || fail "Stale list or incorrect router clock"

if [ "$candidate" != "$base" ]; then
# The GUI splits on commas. Drop unused descriptions and metadata, and
# validate every value used by the selector or the proxy.
awk '
{
	sub(/\r$/, "")
	# Split quoted fields without treating embedded commas as separators.
	n = split($0, c, ",")
	if (index($0, "\"")) {
		n = 1
		c[n] = ""
		quoted = 0
		for (i = 1; i <= length($0); i++) {
			ch = substr($0, i, 1)
			if (ch == "\"") {
				if (quoted && substr($0, i + 1, 1) == "\"") {
					c[n] = c[n] ch
					i++
				}
				else quoted = !quoted
			}
			else if (ch == "," && !quoted) c[++n] = ""
			else c[n] = c[n] ch
		}
		if (quoted) exit 1
	}
	if (n != 14) exit 1
	if (NR == 1) {
		if (c[1] != "Name" || c[8] != "DNSSEC validation" || c[9] != "No logs" ||
		    c[11] != "Resolver address" ||
		    c[12] != "Provider name" || c[13] != "Provider public key") exit 1
		print "Name,Full name,Description,Location,Coordinates,URL,Version,DNSSEC validation,No logs,Namecoin,Resolver address,Provider name,Provider public key,Provider public key TXT record"
		next
	}
	if (c[1] !~ /^[A-Za-z0-9_.-]+$/ || length(c[1]) > 40 || seen[c[1]]++ ||
	    c[7] !~ /^[12]$/ || c[8] !~ /^(yes|no)$/ || c[9] !~ /^(yes|no)$/ ||
	    c[10] !~ /^(yes|no)$/ || c[11] !~ /^[][0-9a-fA-F.:]+$/ ||
	    length(c[11]) > 53 || c[12] !~ /^[A-Za-z0-9_.-]+$/ || length(c[12]) > 253 ||
	    length(c[13]) > 79 || c[13] ~ /[^0-9a-fA-F:]/) exit 1
	key = c[13]
	gsub(/:/, "", key)
	if (length(key) != 64) exit 1
	if (length(c[13]) != 64) {
		if (length(c[13]) != 79) exit 1
		for (i = 5; i < 79; i += 5)
			if (substr(c[13], i, 1) != ":") exit 1
	}
	print c[1] "," c[1] ",,,,," c[7] "," c[8] "," c[9] "," c[10] "," c[11] "," c[12] "," c[13] ","
}
END { if (NR < 2) exit 1 }
' "$list.raw" > "$candidate" || fail "Invalid CSV"
fi

# Use the same field order as dnscrypt_saved(). Compare the live saved
# endpoint, never an older key from the boot image.
record() {
	awk -F, -v name="$resolver" 'NR > 1 && $1 == name && NF == 14 {
		print $1 "<" $11 "<" $12 "<" $13 "<" $8 "<" $9
		exit
	}' "$1"
}

case "$saved" in
	"$resolver<"*"<"*"<"*"<"*"<"*) current=$saved ;;
	*) current=$(record "$base") || fail "Cannot read current list" ;;
esac
new=$(record "$candidate") || fail "Cannot read candidate list"
restart=0
missing=0
if [ -z "$new" ]; then
	[ -n "$current" ] || fail "No saved endpoint for missing resolver"
	missing=1
	new=$current
elif [ "${current%<*<*}" != "${new%<*<*}" ]; then
	dnscrypt-proxy -t 0 -L "$candidate" -R "$resolver" >/dev/null 2>&1 ||
		fail "New resolver certificate check failed"
	restart=1
fi

unchanged() {
	enabled && [ "$(nvram get dnscrypt_resolver)" = "$resolver" ] &&
	[ "$(nvram get dnscrypt_resolver_data)" = "$1" ] &&
	[ -z "$(nvram get action_service)" ]
}

set_record() {
	nvram set "dnscrypt_resolver_data=$1" &&
	[ "$(nvram get dnscrypt_resolver_data)" = "$1" ]
}

rollback() {
	if [ "$base" = "$list" ]; then
		mv -f "$list.prev" "$list" || fail "Cannot restore last list"
	else
		rm -f "$list" || fail "Cannot restore bundled list"
	fi
	if [ "$(nvram get dnscrypt_resolver_data)" = "$new" ]; then
		set_record "$saved" || fail "Cannot restore saved resolver"
	fi
	enabled && service dnscrypt restart
	fail "$1, restored previous resolver"
}

# Serialize only publication with tomato.cgi. A simultaneous GUI save
# during download or probing cancels this attempt.
exec 8>"$list.publish" || exit 1
flock -n 8 || exit 0
unchanged "$saved" || exit 0
printf '%s %s\n' "$now" "$stamp" > "$list.tmp" || fail "Cannot write update state"
if [ "$restart" = 1 ] && [ "$base" = "$list" ]; then
	ln -f "$list" "$list.prev" || fail "Cannot preserve previous list"
fi

# Migrate legacy configurations in RAM without writing flash just for
# metadata. GUI Save already persists the selection for new configurations.
changed=0
if [ "$restart" = 1 ] || [ "$current" != "$saved" ]; then
	set_record "$new" || fail "Cannot set resolver data"
	changed=1
fi
updated=0
if [ "$candidate" != "$base" ] && ! cmp -s "$candidate" "$list"; then
	if ! rm -f "$list.minisig" || ! mv -f "$candidate" "$list"; then
		[ "$changed" = 0 ] || set_record "$saved"
		fail "Cannot install list"
	fi
	updated=1
fi
if [ "$restart" = 1 ]; then
	service dnscrypt restart && sleep 2 && pidof dnscrypt-proxy >/dev/null ||
		rollback "DNSCrypt restart failed"
	unchanged "$new" || rollback "Settings changed"
	if [ "$(nvram get debug_nocommit)" = 1 ]; then
		logger -t "$tag" "Resolver changed in RAM only (debug_nocommit)"
	else
		nvram commit >/dev/null || rollback "NVRAM commit failed"
	fi
fi
if [ "$candidate" != "$base" ]; then
	mv -f "$list.sig" "$list.minisig" || fail "Cannot save verified signature"
fi
mv -f "$list.tmp" "$list.state" || fail "Cannot save update state"
if [ "$missing" = 1 ]; then
	logger -t "$tag" "Selected resolver absent from upstream, keeping saved endpoint"
fi
if [ "$updated" = 1 ]; then
	logger -t "$tag" "Installed signed DNSCrypt resolver list ($stamp)"
fi
