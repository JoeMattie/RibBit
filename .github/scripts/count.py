"""How often does a test program of a finished build end with an error although its tests have passed?
Use: count.py <encoder|whole|own> <minutes>"""
import collections, concurrent.futures, json, os, pathlib, subprocess, sys, time

BUILD = pathlib.Path("build/app-release").resolve()
part, minutes = sys.argv[1], float(sys.argv[2])
name = "windows_mp3" if part == "own" else "app_files_tests_ExportMp3Test"
tests = json.loads((BUILD / "tests.json").read_text(encoding="utf-8"))["tests"]
words = next(t["command"] for t in tests if t["name"] == name)
words = [str(next(BUILD.rglob(pathlib.PureWindowsPath(words[0]).name))), *words[1:]]
if part == "encoder":
    words.append("-tc=this computer's own encoder*")
print(words, flush=True)
found, said, end = collections.Counter(), {}, time.time() + 60 * minutes


def loop(_):
    while time.time() < end:
        ran = subprocess.run(words, capture_output=True, text=True, errors="replace")
        how = (hex(ran.returncode & 0xFFFFFFFF), "passed" if "Status: SUCCESS!" in ran.stdout else "no word of success")
        found[how] += 1
        said.setdefault(how, ran.stdout[-1200:])


with concurrent.futures.ThreadPoolExecutor(4) as pool:
    list(pool.map(loop, range(4)))
print(f"RESULT {part} of {os.environ['BUILD_NAME']}: {sum(found.values())} runs, "
      + ", ".join(f"{code} and {word}: {times}" for (code, word), times in found.items()), flush=True)
for how, text in said.items():
    print(f"--- {how}\n{text}", flush=True)
