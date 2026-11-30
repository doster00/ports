#!/usr/bin/env python3
"""forceclose: saida de emergencia para consoles com EmulationStation + systemd (dArkOS, ArkOS e parecidos).

Aperte START + L3 (analogico esquerdo apertado) juntos: tudo o que foi aberto depois do boot e fechado e o console volta ao
EmulationStation como estava ao ligar. Serve para ports que nao saem com SELECT+START, travam a tela ou
deixam o ES parado.

O que a acao faz, nesta ordem:
  1. SIGTERM em todos os processos abertos pelo EmulationStation (jogos, ports, gptokeyb...), espera 2 s
     e SIGKILL no que sobrar;
  2. para os servicos temporarios (systemd-run) que nao existiam no boot (ex.: unidades de ports que
     param o ES e rodam por fora);
  3. mata processos de ports que escaparam (caminho em /roms, /tmp, PortMaster), sem tocar em sessoes
     de login/ssh;
  4. desmonta squashfs/loop montados depois do boot (runtimes do PortMaster);
  5. apaga o canal de mensagens do PortMaster que pode ter ficado aberto (/dev/shm/portmaster);
  6. CPU/GPU em modo normal (perfnorm, ou os governadores anotados no boot) e brilho, se ficou zerado;
  7. reinicia o EmulationStation.
Se nada estiver aberto e o ES estiver rodando, nao faz nada.

SELECT + START (opcional, desligado por padrao; SELECT_START=1 no forceclose.conf liga): o forceclose nao atropela quem ja trata esse combo
(gptokeyb, RetroArch, o proprio port). Ao apertar, anota o que esta aberto e espera 4 s:
  - se algum desses processos fechou, o port esta saindo sozinho: so confere 20 s depois e, se o ES nao
    voltou ou sobrou algo, completa a limpeza;
  - se nada fechou, ninguem tratou o combo: faz a mesma acao do START+L3.

Sem dependencias: so a biblioteca padrao do Python 3.
uso: forceclose.py              servico (le os controles e espera o combo)
     forceclose.py --agora      executa a acao uma vez (teste)
     forceclose.py --simular    mostra o que a acao faria, sem fazer
Opcoes no forceclose.conf (FORCECLOSE_CONF): START_L3, SELECT_START, SEGURAR. FORCECLOSE_ES: unidade do ES."""
import fcntl
import glob
import json
import os
import select
import signal
import struct
import subprocess
import sys
import time

ES_UNIT = os.environ.get("FORCECLOSE_ES", "emulationstation")
CONF_PATH = os.environ.get("FORCECLOSE_CONF", "")
# opcoes; o forceclose.conf (relido a cada 3 s) sobrepoe estes valores
CONF = {"START_L3": True, "SELECT_START": False,
        "SEGURAR": float(os.environ.get("FORCECLOSE_SEGURAR", "0"))}
_conf_mtime = None


def load_conf():
    """forceclose.conf: linhas CHAVE=valor. START_L3=1/0, SELECT_START=1/0, SEGURAR=segundos."""
    global _conf_mtime
    if not CONF_PATH:
        return
    try:
        mtime = os.path.getmtime(CONF_PATH)
    except OSError:
        return
    if mtime == _conf_mtime:
        return
    _conf_mtime = mtime
    try:
        for line in open(CONF_PATH, encoding="utf-8", errors="replace"):
            line = line.split("#", 1)[0].strip()
            if "=" not in line:
                continue
            k, v = (x.strip() for x in line.split("=", 1))
            k = k.upper()
            if k == "SELECT_L3":                 # nome antigo (o combo era SELECT+L3)
                k = "START_L3"
            if k in ("START_L3", "SELECT_START"):
                CONF[k] = v.lower() not in ("0", "nao", "não", "off", "false", "desligado")
            elif k == "SEGURAR":
                CONF[k] = min(10.0, max(0.0, float(v.replace(",", "."))))
    except (OSError, ValueError) as e:
        log("forceclose.conf com erro (%s): mantidos os valores anteriores" % e)
        return
    log("config: START+L3 %s, SELECT+START %s, segurar %.1f s" % (
        "ligado" if CONF["START_L3"] else "DESLIGADO", "ligado" if CONF["SELECT_START"] else "DESLIGADO",
        CONF["SEGURAR"]))
SS_WAIT, SS_FINAL = 4.0, 20.0          # segundos: espera por quem trata o combo; prazo para a saida terminar
STATE_DIR = "/run/forceclose"
BASELINE = STATE_DIR + "/inicio.json"

EV_KEY = 1
BTN_SELECT, BTN_START, BTN_THUMBL = 0x13a, 0x13b, 0x13d
EVENT = "llHHi"
EVENT_SIZE = struct.calcsize(EVENT)

# processos de port reconhecidos pelo caminho ou pelo nome (passo 3)
PORT_PATHS = ("/roms/", "/roms2/", "/opt/system/Tools/PortMaster", "/opt/tools/PortMaster",
              "/tmp/", "/dev/shm/", "/storage/roms/")
PORT_NAMES = {"gptokeyb", "gptokeyb2", "pugwash", "harbourmaster", "westonwrap", "wp_weston", "weston",
              "seatd", "Xwayland", "sway", "box64", "box86", "retroarch", "retroarch32"}
SYSTEM_PREFIXES = ("systemd-", "dbus", "user@", "user-runtime-dir@", "getty@", "serial-getty@", "ssh",
                   "session-", "forceclose", "NetworkManager", "wpa_supplicant", "bluetooth", "polkit",
                   "cron", "rsyslog", "connman", "avahi", "ModemManager")


def log(msg):
    print("[forceclose] " + msg, flush=True)


def run(cmd, timeout=15):
    try:
        return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=timeout,
                              universal_newlines=True).stdout
    except (OSError, subprocess.SubprocessError):
        return ""


# --- estado do sistema --------------------------------------------------------------------------------------
def active_units():
    out = run(["systemctl", "list-units", "--type=service,scope", "--state=active", "--no-legend", "--plain"])
    return sorted({line.split()[0] for line in out.splitlines() if line.strip()})


def unit_prop(unit, prop):
    return run(["systemctl", "show", "-p", prop, "--value", unit]).strip()


def unit_pids(unit):
    cg = unit_prop(unit, "ControlGroup")
    for root in ("/sys/fs/cgroup", "/sys/fs/cgroup/unified", "/sys/fs/cgroup/systemd"):
        try:
            return [int(x) for x in open(root + cg + "/cgroup.procs").read().split()]
        except (OSError, ValueError):
            continue
    return []


def mounts():
    res = []
    try:
        for line in open("/proc/self/mountinfo"):
            left, _, right = line.partition(" - ")
            point = left.split()[4].replace("\\040", " ")
            fstype, source = (right.split() + ["", ""])[:2]
            res.append([point, fstype, source])
    except OSError:
        pass
    return res


def governors():
    res = {}
    for p in glob.glob("/sys/devices/system/cpu/cpufreq/policy*/scaling_governor") + \
            glob.glob("/sys/class/devfreq/*/governor"):
        try:
            res[p] = open(p).read().strip()
        except OSError:
            pass
    return res


def brightness_files():
    return glob.glob("/sys/class/backlight/*/brightness")


def snapshot():
    data = {"unidades": active_units(), "montagens": mounts(), "governadores": governors(),
            "brilho": {}, "hora": time.strftime("%Y-%m-%d %H:%M:%S")}
    for f in brightness_files():
        try:
            data["brilho"][f] = int(open(f).read().strip())
        except (OSError, ValueError):
            pass
    os.makedirs(STATE_DIR, exist_ok=True)
    with open(BASELINE, "w") as f:
        json.dump(data, f, indent=1)
    log("estado do boot anotado: %d servicos, %d montagens" % (len(data["unidades"]), len(data["montagens"])))
    return data


def load_baseline():
    try:
        return json.load(open(BASELINE))
    except (OSError, ValueError):
        return snapshot()


# --- processos ----------------------------------------------------------------------------------------------
def proc_info(pid):
    try:
        with open("/proc/%d/stat" % pid) as f:
            stat = f.read()
        ppid = int(stat[stat.rindex(")") + 2:].split()[1])
        comm = stat[stat.index("(") + 1:stat.rindex(")")]
        cmd = open("/proc/%d/cmdline" % pid, "rb").read().replace(b"\0", b" ").decode("utf-8", "replace")
        cg = open("/proc/%d/cgroup" % pid).read().strip().split("\n")[-1].split(":", 2)[-1]
        return {"pid": pid, "ppid": ppid, "comm": comm, "cmd": cmd.strip(), "cgroup": cg}
    except (OSError, ValueError, IndexError):
        return None


def proc_age(pid):
    """segundos desde que o processo comecou (0 se nao existe)."""
    try:
        with open("/proc/%d/stat" % pid) as f:
            stat = f.read()
        start = int(stat[stat.rindex(")") + 2:].split()[19]) / os.sysconf("SC_CLK_TCK")
        return float(open("/proc/uptime").read().split()[0]) - start
    except (OSError, ValueError, IndexError):
        return 0.0


def all_procs():
    res = {}
    for d in os.listdir("/proc"):
        if d.isdigit():
            info = proc_info(int(d))
            if info and info["cmd"]:            # sem cmdline = thread do kernel
                res[info["pid"]] = info
    return res


def descendants(procs, root):
    kids, out, todo = {}, [], [root]
    for p in procs.values():
        kids.setdefault(p["ppid"], []).append(p["pid"])
    while todo:
        for k in kids.get(todo.pop(), []):
            out.append(k)
            todo.append(k)
    return out


def es_main_pid():
    try:
        return int(unit_prop(ES_UNIT, "MainPID") or 0)
    except ValueError:
        return 0


def es_core(procs, main):
    """O proprio ES: o processo principal da unidade e o binario emulationstation filho dele."""
    core = {main}
    for pid in descendants(procs, main):
        p = procs[pid]
        if p["comm"].startswith("emulationstatio") and "emulationstation" in p["cmd"].split(" ")[0]:
            core.add(pid)
    return core


def is_port_process(p):
    if p["comm"] in PORT_NAMES:
        return True
    exe = p["cmd"].split(" ")[0]
    return any(exe.startswith(x) or (" " + x) in p["cmd"] for x in PORT_PATHS)


def signal_all(pids, sig):
    for pid in pids:
        try:
            os.kill(pid, sig)
        except OSError:
            pass


def wait_gone(pids, seconds):
    end = time.time() + seconds
    while time.time() < end:
        pids = [p for p in pids if os.path.exists("/proc/%d" % p)]
        if not pids:
            return []
        time.sleep(0.1)
    return pids


# --- acao ---------------------------------------------------------------------------------------------------
def plan(base):
    procs = all_procs()
    me = os.getpid()
    main = es_main_pid()
    core = es_core(procs, main) if main else set()
    victims = [p for p in descendants(procs, main) if p not in core] if main else []

    new_units = []
    for u in active_units():
        if u in base["unidades"] or u.startswith(SYSTEM_PREFIXES) or u == ES_UNIT + ".service":
            continue
        if unit_prop(u, "Transient") == "yes":
            new_units.append(u)

    strays = []
    for p in procs.values():
        if p["pid"] in (1, me) or p["pid"] in victims or p["pid"] in core:
            continue
        cg = p["cgroup"]
        if "/session-" in cg or "/user@" in cg or "forceclose" in cg:
            continue                               # login, ssh e o proprio forceclose
        if is_port_process(p):
            strays.append(p["pid"])

    base_points = {m[0] for m in base["montagens"]}
    new_mounts = [m for m in mounts() if m[0] not in base_points and
                  (m[1] in ("squashfs", "overlay", "fuse.squashfuse") or m[2].startswith("/dev/loop"))]
    return procs, main, victims, new_units, strays, new_mounts


def describe(procs, pids):
    return ", ".join("%s(%d)" % (procs[p]["comm"], p) for p in pids if p in procs) or "-"


def rescue(simulate=False):
    base = load_baseline()
    procs, main, victims, new_units, strays, new_mounts = plan(base)
    es_up = run(["systemctl", "is-active", ES_UNIT]).strip() == "active"
    log("combo: ES %s; abertos pelo ES: %s; servicos novos: %s; soltos: %s; montagens: %s" % (
        "rodando" if es_up else "PARADO", describe(procs, victims), ", ".join(new_units) or "-",
        describe(procs, strays), ", ".join(m[0] for m in new_mounts) or "-"))
    if es_up and not (victims or new_units or strays or new_mounts):
        log("nada aberto: nada a fazer")
        return
    if simulate:
        return

    targets = victims + strays
    signal_all(targets, signal.SIGCONT)                    # um jogo parado (SIGSTOP) tambem precisa sair
    signal_all(targets, signal.SIGTERM)
    for u in new_units:
        run(["systemctl", "kill", "--signal=SIGTERM", u], timeout=5)
    left = wait_gone(targets, 2.0)
    signal_all(left, signal.SIGKILL)
    for u in new_units:
        run(["systemctl", "stop", u], timeout=10)
        run(["systemctl", "reset-failed", u], timeout=5)
    wait_gone(left, 2.0)

    for m in sorted(new_mounts, key=lambda m: -len(m[0])):  # as mais internas primeiro
        run(["umount", "-l", m[0]], timeout=10)
    for f in glob.glob("/dev/shm/portmaster/pm_*"):
        try:
            os.remove(f)
        except OSError:
            pass

    if os.path.exists("/usr/local/bin/perfnorm") or run(["sh", "-c", "command -v perfnorm"]).strip():
        run(["sh", "-c", "perfnorm"], timeout=10)
    else:
        for path, gov in base["governadores"].items():
            try:
                open(path, "w").write(gov)
            except OSError:
                pass
    for f, value in base["brilho"].items():
        try:
            if int(open(f).read().strip()) == 0 and value > 0:
                open(f, "w").write(str(value))
        except (OSError, ValueError):
            pass

    run(["systemctl", "reset-failed", ES_UNIT], timeout=5)
    run(["systemctl", "restart", ES_UNIT], timeout=30)
    log("pronto: ES reiniciado")


# --- leitura dos controles ----------------------------------------------------------------------------------
def ioc(direction, nr, size):
    return (direction << 30) | (size << 16) | (ord("E") << 8) | nr


def is_pad(fd):
    """controle com START e L3 (2) ou so START e SELECT, sem L3 (1, so SELECT+START); 0 = nao."""
    buf = bytearray(96)
    try:
        fcntl.ioctl(fd, ioc(2, 0x20 + EV_KEY, len(buf)), buf)     # EVIOCGBIT(EV_KEY)
    except OSError:
        return 0
    def bit(n):
        return buf[n // 8] >> (n % 8) & 1
    if not bit(BTN_START):
        return 0
    if bit(BTN_THUMBL):
        return 2
    return 1 if bit(BTN_SELECT) else 0


class Pad:
    def __init__(self, path, fd):
        self.path, self.fd = path, fd
        self.down = set()

    def feed(self, typ, code, value):
        if typ == EV_KEY and code in (BTN_SELECT, BTN_START, BTN_THUMBL):
            (self.down.add if value else self.down.discard)(code)

    def combo(self):
        return {BTN_START, BTN_THUMBL} <= self.down

    def select_start(self):
        return {BTN_SELECT, BTN_START} <= self.down


class SelectStart:
    """SELECT+START como reserva: so age se ninguem tratou o combo (ver o comentario do modulo)."""

    def __init__(self):
        self.watch = None

    def pressed(self):
        if self.watch:
            return
        procs, _, victims, new_units, strays, _ = plan(load_baseline())
        pids = victims + strays
        for u in new_units:
            pids += [p for p in unit_pids(u) if p not in pids]
        # so processos com mais de 3 s de vida: comandos curtos (scripts do ES, systemctl...) fecham sozinhos
        # e seriam confundidos com um port saindo
        pids = [p for p in pids if proc_age(p) > 3]
        if pids:
            self.watch = {"t0": time.time(), "pids": pids, "fase": 1}
            log("SELECT+START: abertos %s; esperando %g s por quem trata o combo" % (
                ", ".join("%s(%d)" % (procs[p]["comm"] if p in procs else "?", p) for p in pids), SS_WAIT))

    def tick(self):
        w = self.watch
        if not w:
            return
        alive = [p for p in w["pids"] if os.path.exists("/proc/%d" % p)]
        elapsed = time.time() - w["t0"]
        es_up = None
        if w["fase"] == 1 and elapsed >= SS_WAIT:
            if len(alive) == len(w["pids"]):
                log("SELECT+START: nada fechou em %g s: ninguem tratou o combo" % SS_WAIT)
                self.watch = None
                rescue()
                return
            w["fase"] = 2
            log("SELECT+START: o port esta saindo sozinho; confiro em %g s" % SS_FINAL)
        if w["fase"] == 2:
            if not alive:
                es_up = run(["systemctl", "is-active", ES_UNIT]).strip() == "active"
                if es_up:
                    log("SELECT+START: o port saiu e o ES voltou")
                    self.watch = None
                    return
            if elapsed >= SS_FINAL:
                log("SELECT+START: a saida nao terminou em %g s: completando" % SS_FINAL)
                self.watch = None
                rescue()


def scan(pads):
    for path in sorted(glob.glob("/dev/input/event*")):
        if path in pads:
            continue
        try:
            fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
        except OSError:
            continue
        kind = is_pad(fd)
        if kind:
            pads[path] = Pad(path, fd)
            log("controle: %s%s" % (path, "" if kind == 2 else " (sem L3: so SELECT+START)"))
        else:
            os.close(fd)


def wait_for_es(limit=120):
    end = time.time() + limit
    while time.time() < end:
        if run(["systemctl", "is-active", ES_UNIT]).strip() == "active":
            time.sleep(10)                                # deixa o ES terminar de subir
            return
        time.sleep(2)


def serve():
    # uma vez por boot (/run e apagado ao ligar): se o servico reiniciar com um jogo aberto, o estado
    # anotado continua sendo o do boot
    if not os.path.exists(BASELINE):
        wait_for_es()
        snapshot()
    else:
        log("usando o estado anotado no boot")
    pads, held_since, fired, last_scan = {}, None, False, 0
    ss, ss_was = SelectStart(), False
    while True:
        if time.time() - last_scan > 3:
            load_conf()
            scan(pads)
            last_scan = time.time()
        r, _, _ = select.select([p.fd for p in pads.values()], [], [], 0.25) if pads else ([], [], time.sleep(0.25))
        for pad in list(pads.values()):
            if pad.fd not in r:
                continue
            try:
                data = os.read(pad.fd, EVENT_SIZE * 64)
            except BlockingIOError:
                continue
            except OSError:                                  # controle desconectado
                os.close(pad.fd)
                del pads[pad.path]
                continue
            for i in range(0, len(data) - EVENT_SIZE + 1, EVENT_SIZE):
                _, _, typ, code, value = struct.unpack_from(EVENT, data, i)
                pad.feed(typ, code, value)
        now_combo = any(p.combo() for p in pads.values())
        if not now_combo:
            held_since, fired = None, False
        elif held_since is None:
            held_since = time.time()
        # SEGURAR=0 (padrao): age no instante em que os dois botoes estao apertados juntos
        if now_combo and not fired and CONF["START_L3"] and time.time() - held_since >= CONF["SEGURAR"]:
            fired = True
            try:
                rescue()
            except Exception as e:                           # o servico nunca pode cair
                log("erro na acao: %r" % (e,))
            for p in pads.values():
                p.down.clear()
            ss.watch = None
        if CONF["SELECT_START"] and not fired:
            try:
                ss_now = any(p.select_start() for p in pads.values())
                if ss_now and not ss_was:
                    ss.pressed()
                ss_was = ss_now
                ss.tick()
            except Exception as e:
                log("erro no SELECT+START: %r" % (e,))
                ss.watch = None


def main():
    if os.geteuid() != 0:
        sys.exit("forceclose: precisa rodar como root")
    if "--agora" in sys.argv:
        rescue()
    elif "--simular" in sys.argv:
        rescue(simulate=True)
    else:
        serve()


if __name__ == "__main__":
    main()
