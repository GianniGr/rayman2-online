"""Verify the guest roster boundary against the pinned engine, in memory."""
import io
from pathlib import Path
import tarfile
import unittest
from unittest.mock import patch

from actors import install as actors
from life import install as life
from view import install as view


ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless((ROOT / "base.tar").is_file(), "Requires the pinned engine archive")
class ViewStepTests(unittest.TestCase):
    def test_one_roster_for_allocation_and_camera(self):
        source = Path("Rayman2.exe/src")
        files = {}
        with tarfile.open(ROOT / "base.tar") as archive:
            for name in ("GAM/GameEng.c", "GAM/Always.c", "GAM/Collisio.c",
                          "GAM/Objinit.c", "AI/Procedur.c", "AI/CAM_Fnct.c", "AI/CAM_Proc.c",
                          "AI/Operator.c", "HIE/HieDraw.c", "SCT/Sectdraw.c", "INO/INO.c"):
                path = source / name
                with archive.extractfile(path.as_posix()) as stream:
                    files[path] = stream.read()

        # Stage the actual actor, view and pause hooks without a checkout.
        read, original_open = Path.read_bytes, Path.open
        with patch.object(Path, "read_bytes", lambda p: files[p] if p in files else read(p)), \
             patch.object(Path, "write_bytes", lambda p, data: files.update({p: data})), \
             patch.object(life.shutil, "copyfile"):
            actors.install(Path("."))
            with patch.object(Path, "open", lambda p, mode: io.BytesIO() if mode == "xb"
                              else original_open(p, mode)), patch("builtins.print"):
                view.install(Path("."))
            life.install(Path("."))

        engine = files[source / "GAM/GameEng.c"].replace(b"\r\n", b"\n")
        body = engine.split(b"void fn_vEngine(void)", 1)[1].split(b"\n}", 1)[0]
        self.assertEqual(body.count(b"oso_poll();"), 1)
        full = body.split(b"M_IfCanDoFullStep()\n    if (!fn_bIsEngineInPause())\n    {", 1)[1]
        step = full.split(b"\n    }", 1)[0]
        # Party pause/retry must still receive updates, but a draw-only
        # pass must never retake a snapshot between allocation and camera.
        order = [step.index(call) for call in (
            b"oso_poll();", b"if (oso_party_paused() && oso_local_menu_open()", b"!oso_party_paused() && !oso_reconnecting()",
            b"oso_actor_tick(hMainChar);", b"oso_life_sync_roster();",
            b"oso_life_tick();\n        }\n        oso_view_apply();",
            b"oso_preview_begin(1);", b"CAM_fn_vCameraManagement();")]
        menu = step.split(b"if (oso_party_paused() && oso_local_menu_open()", 1)[1].split(b"\n        }", 1)[0]
        self.assertIn(b"!oso_reconnecting()", menu)
        self.assertIn(b"!oso_life_wiped()", menu)
        self.assertIn(b"HIE_fn_vInitMatrixStack();", menu)
        self.assertIn(b"fn_vTreatDynamicHierarchy(gp_stDynamicWorld, hMainChar,", menu)
        self.assertNotIn(b"fn_vTreatDynamicHierarchyOfPlatForms", menu)
        self.assertNotIn(b"oso_actor_tick", menu)
        self.assertIn(b"(!GAM_g_bEngineFrozen && !oso_party_paused())\n                || (fn_ulStandardGameGetCustomBits(hStdGame) & GAM_C_CustBitUnfreezable)", engine)
        self.assertEqual(order, sorted(order))
        self.assertNotIn(b"oso_poll();", (ROOT / "view/oso_view.h").read_bytes())
        draw = files[source / "SCT/Sectdraw.c"].split(b"void __cdecl SCT_fn_vSendSectorToViewportDynamic(", 1)[1]
        order = [draw.index(call) for call in (
            b"return;", b"SECT_fn_vSendFogToViewport(", b"GEO_vSetZFarTransparencyZone(",
            b"oso_razor_view_send(", b"hCharacterSO = hCharacter->hPointerOfCharacter;",
            b"if (oso_razor_view_hide(hCharacterSO)) continue;", b"SHW_fn_vSetShadowCaster(")]
        self.assertEqual(order, sorted(order))
