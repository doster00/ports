#!/bin/bash
docker run --rm -v ~/gk/okko:/w alpine rm -rf /w/rehearse
ls -ld ~/gk/okko/rehearse 2>&1
