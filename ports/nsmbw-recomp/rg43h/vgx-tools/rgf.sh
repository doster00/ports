#!/bin/bash
# uso: rgf.sh arquivo-local.sh  (roda o arquivo no RG43H)
O="-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=8"
ssh $O ark@$CONSOLE_IP 'bash -s' < "$1"
