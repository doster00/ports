#!/bin/bash
python3 --version; python3 -c "import cryptography; from compression import zstd; print('ok')"; ~/sw/venv-dm/bin/python -c "import cryptography; from compression import zstd; print('venv ok')"
