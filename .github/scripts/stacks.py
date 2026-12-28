"""Runs the test of the real build under the debugger until its heap is damaged a few times, and prints all threads."""
import concurrent.futures, json, os, pathlib, subprocess, sys, time

BUILD = pathlib.Path("build/app-release").resolve()
CDB = r"C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe"
app = str(next(BUILD.rglob("app_files_tests.exe")))
env = {**os.environ, "_NT_SYMBOL_PATH": r"srv*C:\symbols*https://msdl.microsoft.com/download/symbols"}
say = ".echo DAMAGED; .lastevent; kn 60; .echo ALLTHREADS; ~*kn 40; .echo ANALYZE; !analyze -v; .echo MODULES; lm; q"
pathlib.Path("look.txt").write_text(f'sxe -c "{say}" c0000374\nsxe -c "{say}" bpe\nsxe -c "{say}" av\ng\nq\n')
end, runs, hits = time.time() + 60 * float(sys.argv[1]), [], []


def loop(_):
    while time.time() < end and len(hits) < 2:
        try:
            text = subprocess.run([CDB, "-hd", "-cf", "look.txt", app, "-sf=*ExportMp3Test.cpp", "-tc=this computer's own encoder*"],
                                  capture_output=True, text=True, errors="replace", env=env, timeout=240).stdout
        except subprocess.TimeoutExpired:
            text = "too long"
        runs.append(len(text))
        if "\nDAMAGED" in text:
            hits.append(text)


with concurrent.futures.ThreadPoolExecutor(4) as pool:
    list(pool.map(loop, range(4)))
print(f"RESULT under the debugger: {len(runs)} runs, {len(hits)} damaged", flush=True)
for text in hits[:3]:
    print("=========== ONE\n" + text[text.find("\nDAMAGED") - 1500:][:60000], flush=True)
