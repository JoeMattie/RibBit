"""Runs one test program of a finished build many times, to see how often its heap is damaged and by what.

Use: try_heap.py <way> <minutes>. The ways are at the end.
"""
import collections, concurrent.futures, glob, json, os, pathlib, subprocess, sys, time, winreg

BUILD = pathlib.Path("build/app-release").resolve()
DUMPS = pathlib.Path("dumps").resolve()
IMAGE = r"SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options"
DEBUGGERS = r"C:\Program Files (x86)\Windows Kits\10\Debuggers\x64"
OWN = "this computer's own encoder*"


def command(test):
    tests = json.loads((BUILD / "tests.json").read_text(encoding="utf-8"))["tests"]
    return next(t["command"] for t in tests if t["name"] == test)


def here(words):
    """The same program on this machine."""
    return [str(next(BUILD.rglob(pathlib.PureWindowsPath(words[0]).name))), *words[1:]]


def set_values(path, **values):
    with winreg.CreateKeyEx(winreg.HKEY_LOCAL_MACHINE, path, 0, winreg.KEY_WRITE | winreg.KEY_WOW64_64KEY) as key:
        for name, value in values.items():
            kind = winreg.REG_DWORD if isinstance(value, int) else winreg.REG_EXPAND_SZ
            winreg.SetValueEx(key, name, 0, kind, value)


def repeat(name, words, minutes, together, flags=None):
    program = pathlib.Path(words[0]).name
    DUMPS.mkdir(exist_ok=True)
    set_values(rf"SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\{program}",
               DumpFolder=str(DUMPS), DumpType=2, DumpCount=6)
    if flags:
        set_values(rf"{IMAGE}\{program}", **flags)
    end, found, said = time.time() + 60 * minutes, collections.Counter(), {}

    def loop(_):
        while time.time() < end:
            ran = subprocess.run(words, capture_output=True, text=True, errors="replace")
            code = ran.returncode & 0xFFFFFFFF
            found[code] += 1
            said.setdefault(code, ran.stdout[-1500:])

    with concurrent.futures.ThreadPoolExecutor(together) as pool:
        list(pool.map(loop, range(together)))
    print(f"RESULT {name}: " + ", ".join(f"{hex(code)}: {times}" for code, times in found.items()), flush=True)
    for code, text in said.items():
        if code:
            print(f"--- {name} ended with {hex(code)} and said:\n{text}", flush=True)


def explain():
    symbols = r"srv*C:\symbols*https://msdl.microsoft.com/download/symbols"
    commands = "!analyze -v; .echo ALLSTACKS; ~*kn 40; .echo HEAP; !heap -s -v; .echo MODULES; lm; q"
    for dump in sorted(glob.glob(str(DUMPS / "*.dmp")))[:2]:
        print(f"=== {dump}", flush=True)
        try:
            text = subprocess.run([os.path.join(DEBUGGERS, "cdb.exe"), "-z", dump, "-y", symbols, "-c", commands],
                                  capture_output=True, text=True, errors="replace", timeout=200).stdout
        except (OSError, subprocess.TimeoutExpired) as why:
            text = str(why)
        print(text[:60000], flush=True)


way, minutes = sys.argv[1], float(sys.argv[2])
app = here(command("app_files_tests_ExportMp3Test"))
print("the program:", app, "debuggers:", os.path.isdir(DEBUGGERS), flush=True)
FULL = {"GlobalFlag": 0x02000000, "PageHeapFlags": 0x3}
if way == "plain":
    repeat("the whole test", app, minutes, 4)
elif way == "halves":
    repeat("only the encoder of Windows", [*app, f"-tc={OWN}"], minutes / 2, 4)
    repeat("all but the encoder of Windows", [*app, f"-tce={OWN}"], minutes / 2, 4)
elif way == "page-heap":
    repeat("the whole test with page heap", app, minutes, 3, FULL)
elif way == "page-heap-encoder":
    repeat("only the encoder of Windows with page heap", [*app, f"-tc={OWN}"], minutes / 2, 3, FULL)
    repeat("the encoder's own test with page heap", here(command("windows_mp3")), minutes / 2, 2, FULL)
elif way == "checked":
    repeat("the whole test, each block checked when it goes", app, minutes, 4, {"GlobalFlag": 0x70})
explain()
