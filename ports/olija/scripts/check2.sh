source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH" DOTNET_ROOT="$HOME/.dotnet"
export PMUNITY_REPO=~/gk/portmaster-unity PMUNITY=~/gk/portmaster-unity
export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
cd ~/gk/portmaster-unity; git log -1 --format='%h %ci'
file tools/hlslcc/out/pmhlslcc runtime/host/out/ua_host 2>&1
~/gk/target-pmu/release/pmu port check ~/gk/olija/game 2>&1 | sed -n '/^routes:/,/^port config/p'
