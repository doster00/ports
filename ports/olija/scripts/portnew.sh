set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH" DOTNET_ROOT="$HOME/.dotnet"
export PMUNITY_REPO=~/gk/portmaster-unity PMUNITY=~/gk/portmaster-unity
export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
cd ~/gk/ports
~/gk/target-pmu-armhf/release/pmu port new olija --data ~/gk/olija/game 2>&1 | tee /mnt/d/Projetos/ports/olija/port-new.log | head -40
ls ~/gk/ports/olija ~/gk/ports/olija/setup
