#!/bin/bash
ps -eo pid,comm,args | grep -E 'gow|retroarch|emulationstatio' | grep -v grep
