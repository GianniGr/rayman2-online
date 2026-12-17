"""Install optional regression call counters on a clean or OSO-integrated tree.

Run after integrate.py if using both. Rebuild with RAYMAN2_REGRESS and set
OSO_METRICS to a separate writable JSON file alongside R2_REGRESS_OUT.
"""
import argparse
import hashlib
from pathlib import Path

AI = "GAM/ia_dnm.c"
REG = "app/regress.c"
EXPECTED = {
    AI: {"e3bd9fa53a556841944d330ccd0bbae7d8195314cb20c26a5b48b5282bdd1d02"},
    REG: {"9b1dae1b360aba6c7c4322e42f16e5a7b37c06633f9ab6aa33baf94aac02cac2",
          "b5b722407fa7394561016c4195a752bf73349e2d5c68bc5218e727f9ae1ef98f"},
}

COUNTERS = b"""static char oso_metrics_path[REGRESS_C_lMaxPath];
int oso_metrics_enabled;
unsigned long oso_ai[2], oso_mechanics[2];

"""

REPORT = br"""    if (oso_metrics_enabled) {
        FILE *metrics = fopen(oso_metrics_path, "wt");
        if (metrics != NULL) {
            fprintf(metrics, "{\"ai_main\":%lu,\"ai_other\":%lu,"
                    "\"mechanics_main\":%lu,\"mechanics_other\":%lu}\n",
                    oso_ai[1], oso_ai[0], oso_mechanics[1], oso_mechanics[0]);
            fclose(metrics);
        } else {
            perror(oso_metrics_path);
        }
    }
"""


def install(checkout):
    edits = {}
    for name, hashes in EXPECTED.items():
        path = checkout / "Rayman2.exe/src" / name
        raw = path.read_bytes()
        data = raw.replace(b"\r\n", b"\n")
        if hashlib.sha256(data).hexdigest() not in hashes:
            raise SystemExit(f"Unexpected or already patched {path}. No changes made.")
        if name == AI:
            start = b"void __cdecl fn_vMakeCharacterReact("
            head, body = data.split(start)
            head += b"""#ifdef RAYMAN2_REGRESS
extern int oso_metrics_enabled;
extern unsigned long oso_ai[2], oso_mechanics[2];
#endif
"""
            for suffix, counter in [(b"Think", b"ai"), (b"MechanicallyReact", b"mechanics")]:
                call = b"fn_vMakeCharacter" + suffix + b"(p_stSuperObj);"
                if body.count(call) != 1:
                    raise SystemExit("Unexpected character dispatch")
                body = body.replace(call, call + b"""
#ifdef RAYMAN2_REGRESS
            if (oso_metrics_enabled)
                ++oso_%s[p_stSuperObj == g_stEngineStructure.g_hMainActor];
#endif""" % counter)
            data = head + start + body
        else:
            start = b"int __cdecl REGRESS_fn_bActive(void)"
            data = data.replace(start, COUNTERS + start)
            active = b"    gs_iActive = 1;"
            data = data.replace(active, b"""    oso_metrics_enabled = fn_bEnv("OSO_METRICS", oso_metrics_path, sizeof(oso_metrics_path));
""" + active)
            finish = b"static void fn_vFinish(void)\n{\n"
            data = data.replace(finish, finish + REPORT)
        edits[path] = data.replace(b"\n", b"\r\n") if b"\r\n" in raw else data
    for path, data in edits.items():
        path.write_bytes(data)
    print("Installed OSO_METRICS regression counters in", checkout)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    install(parser.parse_args().checkout)
