#!/bin/bash
which innoextract || echo "sem innoextract"; innoextract --version 2>/dev/null | head -1
