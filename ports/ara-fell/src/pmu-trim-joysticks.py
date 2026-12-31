"""Aplica ao pmu (crates/androiddata/src/ggm.rs) a poda do InputManager: some com os eixos de controles acima de --rewired-joysticks.
O Ara Fell registra 49 controles x 50 entradas (2946 eixos) e a Unity varre a lista inteira a cada Input.GetAxis/GetButton."""
import sys
p = sys.argv[1]; s = open(p).read()
if 'joystick_over' in s: sys.exit(0)
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a); s = s.replace(a, b)
rep('''                let have: BTreeSet<Vec<u8>> = ax.iter().map(name_of).collect();
''', '''                // (Ara Fell: 49 joysticks of 50 entries each, all scanned at every Input.GetAxis)
                let joystick_over = |n: &[u8]| {
                    let s = std::str::from_utf8(n).unwrap_or("");
                    let Some(r) = s.strip_prefix("joystick ").or_else(|| s.strip_prefix("Joy")) else {
                        return false;
                    };
                    let d: String = r.chars().take_while(char::is_ascii_digit).collect();
                    d.parse::<i64>().map_or(false, |j| j > a.rewired_joysticks)
                };
                let before = ax.len();
                ax.retain(|v| !joystick_over(&name_of(v)));
                let trimmed = before - ax.len();
                let have: BTreeSet<Vec<u8>> = ax.iter().map(name_of).collect();
''')
rep('''                if added > 0 {
                    notes.push(format!(
                        "InputManager: {added} Rewired''', '''                if trimmed > 0 {
                    notes.push(format!(
                        "InputManager: {trimmed} of {before} entries left out (joysticks past {})",
                        a.rewired_joysticks
                    ));
                }
                if added == 0 && trimmed > 0 {
                    sf.save_typetree(pid, &t)?;
                }
                if added > 0 {
                    notes.push(format!(
                        "InputManager: {added} Rewired''')
open(p, 'w').write(s)
