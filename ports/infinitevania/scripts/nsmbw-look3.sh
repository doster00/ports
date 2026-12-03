#!/bin/bash
cd ~/nsmbw/base
echo "generated rastreado no git upstream: $(git ls-files generated | wc -l) arquivos"
git ls-files generated | head -3
du -sh generated 2>/dev/null
sed -n 20,40p README.md
grep -n -iE "^#+ .*(release|install|download)" README.md | head
