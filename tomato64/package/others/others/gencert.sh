#!/bin/sh
export PATH=/bin:/usr/bin:/sbin:/usr/sbin:/home/root


. nvram_ops

PID=$$
PIDFILE="/var/run/gencert.pid"
WAITTIMER=0

while [ -f "$PIDFILE" -a $WAITTIMER -lt 14 ]; do
	WAITTIMER=$((WAITTIMER+2))
	sleep $WAITTIMER
done
touch $PIDFILE

OPENSSL=/usr/sbin/openssl

openssl_conf_line_safe() {
	[ "$(printf '%sX' "$1" | tr -d '\r\n')" = "${1}X" ]
}

LANCN=$(NG https_crt_cn)
LANIP=$(NG lan_ipaddr)
LANHOSTNAME=$(NG lan_hostname)
ROUTERNAME=$(NG router_name)

if ! openssl_conf_line_safe "$LANIP"; then
	logger -p WARN -t gencert "invalid lan_ipaddr containing line break; using loopback"
	LANIP="127.0.0.1"
fi
if ! openssl_conf_line_safe "$LANCN"; then
	logger -p WARN -t gencert "invalid https_crt_cn containing line break; ignoring value"
	LANCN=""
fi
if ! openssl_conf_line_safe "$ROUTERNAME"; then
	logger -p WARN -t gencert "invalid router_name containing line break; ignoring value"
	ROUTERNAME=""
fi
if ! openssl_conf_line_safe "$LANHOSTNAME"; then
	logger -p WARN -t gencert "invalid lan_hostname containing line break; ignoring value"
	LANHOSTNAME=""
fi

KEYNAME="key.pem"
CERTNAME="cert.pem"
OPENSSLCNF="/etc/openssl.config.$PID"

set -ef
umask 077
trap 'rm -f "$KEYNAME.$PID" "$CERTNAME.$PID" "server.pem.$PID" "$OPENSSLCNF" "$PIDFILE"' EXIT
cd /etc

# rc runs with HOME=/ on read-only SquashFS. OpenSSL 3 treats a failed
# write to $HOME/.rnd as a req failure even after writing both PEM files.
sed '/^[[:space:]]*RANDFILE[[:space:]]*=/d' /etc/ssl/openssl.cnf > "$OPENSSLCNF"

echo "0.commonName=CN" >> "$OPENSSLCNF"
echo "0.commonName_value=$LANIP" >> "$OPENSSLCNF"
echo "0.organizationName=O" >> "$OPENSSLCNF"
echo "0.organizationName_value=Tomato64" >> "$OPENSSLCNF"
echo "0.organizationalUnitName=OU" >> "$OPENSSLCNF"
echo "0.organizationalUnitName_value=Tomato64 Team" >> "$OPENSSLCNF"
echo "0.emailAddress=E" >> "$OPENSSLCNF"
echo "0.emailAddress_value=root@localhost" >> "$OPENSSLCNF"

# Required extension
sed -i "/\[ v3_ca \]/aextendedKeyUsage=serverAuth" "$OPENSSLCNF"

# Start of SAN extensions
sed -i "/\[ CA_default \]/acopy_extensions=copy" "$OPENSSLCNF"
sed -i "/\[ v3_ca \]/asubjectAltName=@alt_names" "$OPENSSLCNF"
sed -i "/\[ v3_ca \]/akeyUsage = digitalSignature, nonRepudiation, keyEncipherment, dataEncipherment" "$OPENSSLCNF"
sed -i "/\[ v3_req \]/asubjectAltName=@alt_names" "$OPENSSLCNF"
echo "[alt_names]" >> "$OPENSSLCNF"

I=1
# IP
echo "IP.$I = $LANIP" >> "$OPENSSLCNF"
echo "DNS.$I = $LANIP" >> "$OPENSSLCNF" # For broken clients like IE
I=$(($I + 1))

# User-defined SANs (if we have any)
[ "$LANCN" != "" ] && {
	for CN in $LANCN; do
		echo "DNS.$I = $CN" >> "$OPENSSLCNF"
		I=$(($I + 1))
	done
}

# hostnames
[ "$ROUTERNAME" != "" ] && {
	echo "DNS.$I = $ROUTERNAME" >> "$OPENSSLCNF"
	I=$(($I + 1))
}

# lan_hostname normally inherits wan_hostname, which defaults to "unknown".
[ -n "$LANHOSTNAME" ] && [ "$LANHOSTNAME" != "unknown" ] && [ "$ROUTERNAME" != "$LANHOSTNAME" ] && {
	echo "DNS.$I = $LANHOSTNAME" >> "$OPENSSLCNF"
	I=$(($I + 1))
}

# Generate the EC key and self-signed certificate together.
RANDFILE=/dev/urandom $OPENSSL req -batch -new -x509 -nodes -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 \
	-keyout "$KEYNAME.$PID" -out "$CERTNAME.$PID" -days 3653 -sha256 -set_serial "$1" -config "$OPENSSLCNF"

# server.pem for WebDAV SSL
cat "$KEYNAME.$PID" "$CERTNAME.$PID" > "server.pem.$PID"
chmod 640 "$KEYNAME.$PID"
chmod 644 "$CERTNAME.$PID"
mv "$KEYNAME.$PID" "$KEYNAME"
mv "$CERTNAME.$PID" "$CERTNAME"
mv "server.pem.$PID" server.pem

[ "$(date +%s)" -gt 946684800 ] && {
	NS https_crt_timeset=1
} || {
	NS https_crt_timeset=0
}
