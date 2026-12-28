"""Builds race.cpp with one variant of the encoder and runs it many times. Use: variants.py <variant> <how> <wait> <minutes>"""
import collections, concurrent.futures, pathlib, subprocess, sys, time

variant, how, wait, minutes = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
text = pathlib.Path("export/mp3/WindowsMp3Encoder.cpp").read_text(encoding="utf-8")


def change(old, new):
    global text
    assert text.count(old) == 1, (old, text.count(old))
    text = text.replace(old, new)


if "ended" in variant:  # Each encoder is ended as Microsoft asks.
    change("    explicit WindowsMp3Encoder(const PartsOfWindows& parts) : media(parts) {}\n",
           "    explicit WindowsMp3Encoder(const PartsOfWindows& parts) : media(parts) {}\n"
           "    ~WindowsMp3Encoder() override\n    {\n        if (active)\n            active->ShutdownObject();\n"
           "        encoder.Reset();\n        active.Reset();\n    }\n")
    change("&& setUp(kilobitsPerSecond))\n                return Done{};",
           "&& setUp(kilobitsPerSecond)) {\n                active = one;\n                return Done{};\n            }")
    change("    ComPtr<IMFTransform> encoder;\n", "    ComPtr<IMFActivate> active;\n    ComPtr<IMFTransform> encoder;\n")
if "loaded" in variant:  # mfplat.dll stays loaded.
    change("        if (module)\n            FreeLibrary(module);\n", "")
if "running" in variant:  # Media Foundation is never stopped.
    change("        if (isReady())\n            shutDown();\n", "")
if "com" in variant:  # COM stays with the thread.
    change("        if (SUCCEEDED(result))\n            CoUninitialize();\n", "")
pathlib.Path("variant.cpp").write_text(text, encoding="utf-8")
subprocess.run("cl /nologo /std:c++20 /O2 /MD /EHsc /utf-8 /DNOMINMAX /I. variant.cpp .github\\scripts\\race.cpp "
               "/Fe:race.exe ole32.lib mfuuid.lib wmcodecdspuuid.lib", check=True, shell=True)
end, found = time.time() + 60 * minutes, collections.Counter()


def loop(_):
    while time.time() < end:
        found[subprocess.run(["race.exe", how, wait]).returncode & 0xFFFFFFFF] += 1


together = 16 if int(wait) > 1000 else 4
with concurrent.futures.ThreadPoolExecutor(together) as pool:
    list(pool.map(loop, range(together)))
print(f"RESULT {variant}, {how}, {wait} ms: " + ", ".join(f"{hex(c)}: {n}" for c, n in sorted(found.items())), flush=True)
