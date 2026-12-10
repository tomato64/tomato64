#!/bin/sh
echo "Content-Type: application/json"
echo ""
touch /tmp/run_ookla
echo '{"status":"triggered"}'
