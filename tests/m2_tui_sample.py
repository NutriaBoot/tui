"""M2 acceptance: TuiSample is fully operable with a physical keyboard only.

Keys are injected through QEMU's emulated PS/2 keyboard (QMP send-key).
Usage: python tests/m2_tui_sample.py <fw dir with OVMF_CODE.fd, OVMF_VARS.fd, Shell.efi> <TuiSample.efi>
Requires the sibling edk2-setup repository (QEMU harness).
"""
import re
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent / "edk2-setup" / "scripts"))
from qemu_harness import Qemu, QemuConfig, find_qemu, make_esp  # noqa: E402

fw = Path(sys.argv[1])
app = Path(sys.argv[2])
out = HERE.parent / "out" / "m2"
shots = out / "shots"
esp = make_esp(out / "esp", fw / "Shell.efi", "X64", {"TuiSample.efi": app},
               startup="fs0:\\TuiSample.efi\n")
cfg = QemuConfig(qemu=find_qemu("X64"), code_fd=fw / "OVMF_CODE.fd", vars_fd=fw / "OVMF_VARS.fd",
                 workdir=out, esp_dir=esp)


def k(q, *keys, wait=0.15):
    for key in keys:
        q.key(key)
        time.sleep(wait)


with Qemu(cfg) as q:
    q.wait_for("TuiPkg Sample Setup Utility", timeout=60)
    time.sleep(0.5)
    q.screenshot(shots / "01-main.png")

    # Advanced tab: toggle off hides the dependent option
    k(q, "right")
    q.screenshot(shots / "02-advanced.png")
    k(q, "spc")
    q.screenshot(shots / "03-toggle-off.png")
    # Mode: Enter opens the list, choose "Disabled" (index 2)
    k(q, "down", "ret")
    q.screenshot(shots / "04-choice-dialog.png")
    k(q, "down", "down", "ret")
    # Limit: + twice (300), then Enter and type 1234
    k(q, "down", "equal", "equal", "ret")
    q.screenshot(shots / "05-number-dialog.png")
    k(q, "backspace", "backspace", "backspace", "1", "2", "3", "4", "ret")
    # Locked setting ignores +
    k(q, "down", "equal")
    # Run Action -> message box -> OK
    k(q, "down", "ret")
    q.screenshot(shots / "06-message.png")
    k(q, "ret")
    # Scrolling: End, then Home
    k(q, "end")
    q.screenshot(shots / "07-end.png")
    k(q, "home")

    # Boot tab: reorder (move 2nd entry up), then set a password
    k(q, "right", "ret", "down", "shift-equal")
    q.screenshot(shots / "08-order-dialog.png")
    k(q, "ret", "down", "ret", "a", "b", "c", "d")
    q.screenshot(shots / "09-password.png")
    k(q, "ret")

    # Main tab: date (year -1, month 03), text field (append D)
    k(q, "left", "left", "down", "minus", "tab", "0", "3")
    k(q, "down", "down", "ret", "shift-d", "ret")
    q.screenshot(shots / "10-main-edited.png")

    # F1 help, Esc closes it
    k(q, "f1")
    q.screenshot(shots / "11-help.png")
    k(q, "esc")

    # F10 -> Yes
    k(q, "f10")
    q.screenshot(shots / "12-save.png")
    k(q, "ret")
    q.wait_for("TUISAMPLE RESULT", timeout=10)
    time.sleep(0.3)
    q.wait_for(r"TUISAMPLE RESULT[^\n]*dep=\d+", timeout=5, regex=True)
    line = re.search(r"TUISAMPLE RESULT[^\r\n]*", q.plain()).group(0)

print(line)
expect = {"saved": "1", "toggle": "0", "choice": "2", "number": "1234", "text": "ABCD",
          "pwlen": "4", "order": "1023", "date": "20250305", "time": "123456", "act": "1", "dep": "3"}
got = dict(kv.split("=", 1) for kv in line.split()[2:])
bad = {key: (got.get(key), v) for key, v in expect.items() if got.get(key) != v}
if bad:
    print("FAIL m2_tui_sample:", bad)
    sys.exit(1)
print("PASS m2_tui_sample")
