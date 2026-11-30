#!/bin/bash
# uso: rg.sh 'comando remoto'
O="-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=8"
ssh $O ark@$CONSOLE_IP "$1"
