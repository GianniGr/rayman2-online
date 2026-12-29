"""Bounded ASCII frames shared by the client and the authoritative relay."""
import ipaddress
import math
import re

PORT = 28772
MAX_LINE = 8192
MAX_SEQ = 2147483647
INPUT = re.compile(rb"INPUT ([0-9]{1,10}) ([0-9]{1,2})\r?\n")
INPUTX = re.compile(rb"INPUTX ([0-9]{1,10}) ([0-9]{1,5})\r?\n")
INPUTT = re.compile(rb"INPUTT ([0-9]{1,10}) ([0-9]{1,5}) ([0-9]{1,10})(?: ([0-9]{1,5}))?\r?")
SKIP = re.compile(rb"SKIP ([1-9][0-9]{0,9}) ([1-9][0-9]{0,9})\r?")
NAME = re.compile(rb"[A-Za-z0-9_-]{1,15}")
NUMBER = re.compile(rb"[-+]?[0-9.][0-9.eE+-]{0,30}")
AXIS = re.compile(rb"-?[0-9]{1,5}")
CAST_PAIR = re.compile(rb"([1-9][0-9]{0,4}),([1-9][0-9]{0,9})")
MAX_CAST = 8


def endpoint(address):
    ip, sep, port = address.partition(":")
    if sep and not re.fullmatch(r"[0-9]{1,5}", port):
        raise ValueError("Expected IPv4[:port]")
    port = int(port) if sep else PORT
    if not 1 <= port <= 65535:
        raise ValueError("Port must be 1..65535")
    return str(ipaddress.IPv4Address(ip)), port


def coordinates(values, limit=1e7):
    if len(values) != 3:
        return False
    for token in values:
        if not NUMBER.fullmatch(token):
            return False
        value = float(token)
        if not math.isfinite(value) or abs(value) > limit:
            return False
    return True


def byte_value(token):
    return len(token) <= 3 and token.isdigit() and int(token) <= 255


# Extended WORLD detail, negotiated separately from script interactions.
# Native playback also checks the map, local actor, clip and frame storage.
TEENSIE_FIRST = {b"46": 367, b"35": 323, b"85": 404, b"56": 443, b"37": 346,
                 b"99": 412, b"161": 400, b"30": 339, b"78": 349, b"36": 383, b"48": 361, b"62": 371}  # shared/play/escortwire.py
COUNCIL_FRAMES = (30,60,155,287,120,205,359,31,30,200,125,100,231,158,180,61,90,44,53,36)
ESCORT_FRAMES = (1,17,16,34,94,34,100,1,7,9,11,10,98,13,4)


def valid_cast_pose(uid, family, model, flags, detail):
    if (len(detail) > 8 or not detail.isdigit() or detail.startswith(b"0") or
            not byte_value(flags) or int(flags) & 23 != 6):
        return False
    if (uid, family, model) == (b"56", b"ptizetre_cine", b"SDZ_Pitizetre_C"):
        first, frames = 407, COUNCIL_FRAMES
    elif family == b"ptizetre" and model == b"ARG_Ptizetre" and uid in TEENSIE_FIRST:
        first, frames = TEENSIE_FIRST[uid], ESCORT_FRAMES
    else:
        return False
    clip, number = divmod(int(detail), 65536)
    return ((clip, number) == (1, 0) or
            (0 <= clip-first < len(frames) and 1 <= number <= frames[clip-first]))


# Generated PC metadata. P1 site numbers are one-based.
ACTOR_POSES = {
    1: (b"Bast_10", b"47", b"plate_helice", b"JEZ_plateHelice", "platform", {386: 1, 387: 40}),
    2: (b"Bast_10", b"48", b"plate_helice", b"JEZ_plateHelice", "platform", {386: 1, 387: 40}),
    3: (b"Bast_10", b"49", b"plate_helice", b"JEZ_plateHelice", "platform", {386: 1, 387: 40}),
    4: (b"Bast_10", b"50", b"plate_helice", b"JEZ_plateHelice", "platform", {386: 1, 387: 40}),
    5: (b"Bast_20", b"45", b"piranha", b"MIC_PiranhaSaut", "proxy", {397: 1, 398: 22, 399: 2, 400: 2, 401: 8}),
    6: (b"Bast_20", b"53", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {352: 16, 353: 7, 354: 22, 355: 23, 357: 10, 322: 22, 323: 12, 328: 24, 326: 8, 329: 23, 330: 2, 331: 8, 332: 11, 333: 8, 335: 13, 336: 22, 337: 22, 338: 22, 339: 22, 340: 22, 341: 22, 346: 1, 350: 17, 359: 10, 360: 4, 361: 11, 362: 28, 363: 33, 364: 1, 373: 2, 324: 18}),
    7: (b"Bast_20", b"59", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {322: 22, 323: 12, 328: 24, 326: 8, 329: 23, 330: 2, 331: 8, 332: 11, 333: 8, 335: 13, 336: 22, 337: 22, 338: 22, 339: 22, 340: 22, 341: 22, 346: 1, 350: 17, 359: 10, 360: 4, 361: 11, 362: 28, 363: 33, 364: 1, 373: 2, 324: 18, 325: 7, 342: 30}),
    8: (b"Bast_20", b"116", b"interrupteur", b"OLD_interrupteu", "platform", {391: 1, 392: 13, 393: 1, 394: 1, 390: 3, 395: 7, 396: 8}),
    9: (b"Cask_10", b"30", b"porte_bois", b"CEB_porte_bois", "panel", {303: 1, 304: 23}),
    10: (b"Chase_22", b"22", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {301: 22, 302: 12, 307: 24, 305: 8, 308: 23, 315: 22, 316: 22, 317: 22, 318: 22, 319: 22, 320: 22, 338: 10, 339: 4, 340: 11, 341: 28, 342: 33, 343: 1}),
    11: (b"Chase_22", b"34", b"piranha", b"MIC_PiranhaSaut", "proxy", {388: 1, 389: 22, 390: 2, 391: 2, 392: 8}),
    12: (b"Earth_10", b"40", b"tonneau_vase", b"OLD_tonneau_res", "platform", {322: 95}),
    13: (b"GLob_20", b"28", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {341: 22, 342: 12, 347: 24, 345: 8, 348: 23, 355: 22, 356: 22, 357: 22, 358: 22, 359: 22, 360: 22, 378: 10, 379: 4, 380: 11, 381: 28, 382: 33, 383: 1}),
    14: (b"GLob_20", b"47", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {341: 22, 342: 12, 347: 24, 345: 8, 348: 23, 349: 2, 350: 8, 351: 11, 352: 8, 354: 13, 355: 22, 356: 22, 357: 22, 358: 22, 359: 22, 360: 22, 365: 1, 369: 17, 378: 10, 379: 4, 380: 11, 381: 28, 382: 33, 383: 1, 392: 2, 343: 18}),
    15: (b"GLob_30", b"16", b"araignee", b"ARG_Araignee", "proxy", {289: 24, 290: 15, 291: 16, 292: 12, 293: 12, 294: 19, 295: 7, 296: 23, 297: 7, 298: 8, 299: 13}),
    16: (b"Learn_30", b"35", b"tonneau_vase", b"OLD_tonneau_res", "platform", {354: 95}),
    17: (b"Learn_30", b"54", b"piranha", b"MIC_PiranhaSaut", "proxy", {363: 1, 364: 22, 365: 2, 366: 2, 367: 8}),
    18: (b"Learn_31", b"31", b"piranha", b"MIC_PiranhaSaut", "proxy", {319: 1, 320: 22, 321: 2, 322: 2}),
    19: (b"Learn_31", b"33", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {330: 22, 331: 12, 336: 24, 334: 8, 337: 23, 338: 2, 339: 8, 340: 11, 341: 8, 343: 13, 344: 22, 345: 22, 346: 22, 347: 22, 348: 22, 349: 22, 354: 1, 358: 17, 367: 10, 368: 4, 369: 11, 370: 28, 371: 33, 372: 1, 381: 2, 332: 18}),
    20: (b"Learn_40", b"38", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {334: 22, 335: 12, 340: 24, 338: 8, 341: 23, 348: 22, 349: 22, 350: 22, 351: 22, 352: 22, 353: 22, 371: 10, 372: 4, 373: 11, 374: 28, 375: 33, 376: 1}),
    21: (b"Learn_40", b"43", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {334: 22, 335: 12, 340: 24, 338: 8, 341: 23, 348: 22, 349: 22, 350: 22, 351: 22, 352: 22, 353: 22, 371: 10, 372: 4, 373: 11, 374: 28, 375: 33, 376: 1}),
    22: (b"Learn_40", b"60", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {334: 22, 335: 12, 340: 24, 338: 8, 341: 23, 342: 2, 343: 8, 344: 11, 345: 8, 347: 13, 348: 22, 349: 22, 350: 22, 351: 22, 352: 22, 353: 22, 358: 1, 362: 17, 371: 10, 372: 4, 373: 11, 374: 28, 375: 33, 376: 1, 385: 2, 336: 18}),
    23: (b"Learn_40", b"61", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {334: 22, 335: 12, 340: 24, 338: 8, 341: 23, 342: 2, 343: 8, 344: 11, 345: 8, 347: 13, 348: 22, 349: 22, 350: 22, 351: 22, 352: 22, 353: 22, 358: 1, 362: 17, 371: 10, 372: 4, 373: 11, 374: 28, 375: 33, 376: 1, 385: 2, 336: 18}),
    24: (b"Learn_40", b"63", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {334: 22, 335: 12, 340: 24, 338: 8, 341: 23, 342: 2, 343: 8, 344: 11, 345: 8, 347: 13, 348: 22, 349: 22, 350: 22, 351: 22, 352: 22, 353: 22, 358: 1, 362: 17, 371: 10, 372: 4, 373: 11, 374: 28, 375: 33, 376: 1, 385: 2, 336: 18}),
    25: (b"Ly_10", b"38", b"ponton", b"OLD_ponton", "platform", {308: 1, 309: 91, 310: 1, 311: 32, 312: 1, 313: 32, 314: 97, 315: 1, 316: 32, 317: 91, 318: 91, 319: 32, 320: 1}),
    26: (b"Ly_10", b"39", b"ponton", b"OLD_ponton", "platform", {308: 1, 309: 91, 310: 1, 311: 32, 312: 1, 313: 32, 314: 97, 315: 1, 316: 32, 317: 91, 318: 91, 319: 32, 320: 1}),
    27: (b"Ly_10", b"40", b"ponton", b"OLD_ponton", "platform", {308: 1, 309: 91, 310: 1, 311: 32, 312: 1, 313: 32, 314: 97, 315: 1, 316: 32, 317: 91, 318: 91, 319: 32, 320: 1}),
    28: (b"Ly_10", b"41", b"ponton", b"OLD_ponton", "platform", {308: 1, 309: 91, 310: 1, 311: 32, 312: 1, 313: 32, 314: 97, 315: 1, 316: 32, 317: 91, 318: 91, 319: 32, 320: 1}),
    29: (b"Morb_00", b"25", b"araignee", b"ARG_Araignee", "proxy", {348: 24, 349: 15, 350: 16, 351: 12, 352: 12, 353: 19, 354: 7, 355: 23, 356: 7, 357: 8, 358: 13}),
    30: (b"Morb_00", b"28", b"araignee", b"ARG_Araignee", "proxy", {348: 24, 349: 15, 350: 16, 351: 12, 352: 12, 353: 19, 354: 7, 355: 23, 356: 7, 357: 8, 358: 13}),
    31: (b"Morb_00", b"31", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {371: 22, 372: 12, 377: 24, 375: 8, 378: 23, 385: 22, 386: 22, 387: 22, 388: 22, 389: 22, 390: 22, 408: 10, 409: 4, 410: 11, 411: 28, 412: 33, 413: 1}),
    32: (b"Morb_00", b"32", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {371: 22, 372: 12, 377: 24, 375: 8, 378: 23, 385: 22, 386: 22, 387: 22, 388: 22, 389: 22, 390: 22, 408: 10, 409: 4, 410: 11, 411: 28, 412: 33, 413: 1}),
    33: (b"Morb_00", b"33", b"piranha", b"MIC_PiranhaSaut", "proxy", {424: 1, 425: 22, 426: 2, 427: 2, 428: 8}),
    34: (b"Morb_00", b"34", b"piranha", b"MIC_PiranhaSaut", "proxy", {424: 1, 425: 22, 426: 2, 427: 2, 428: 8}),
    35: (b"Morb_00", b"36", b"piranha", b"MIC_PiranhaSaut", "proxy", {424: 1, 425: 22, 426: 2, 427: 2, 428: 8}),
    36: (b"Morb_00", b"37", b"piranha", b"MIC_PiranhaSaut", "proxy", {424: 1, 425: 22, 426: 2, 427: 2, 428: 8}),
    37: (b"Morb_00", b"41", b"araignee", b"ARG_Araignee", "proxy", {348: 24, 349: 15, 350: 16, 351: 12, 352: 12, 353: 19, 354: 7, 355: 23, 356: 7, 357: 8, 358: 13}),
    38: (b"Morb_00", b"44", b"piranha", b"MIC_PiranhaSaut", "proxy", {424: 1, 425: 22, 426: 2, 427: 2, 428: 8}),
    39: (b"Morb_00", b"45", b"araignee", b"ARG_Araignee", "proxy", {348: 24, 349: 15, 350: 16, 351: 12, 352: 12, 353: 19, 354: 7, 355: 23, 356: 7, 357: 8, 358: 13}),
    40: (b"Morb_00", b"50", b"interrupteur", b"OLD_interrupteu", "platform", {342: 1, 343: 13, 344: 1, 345: 1, 341: 3, 346: 7, 347: 8}),
    41: (b"Morb_00", b"55", b"piranha", b"MIC_PiranhaSaut", "proxy", {424: 1, 425: 22, 426: 2, 427: 2, 428: 8}),
    42: (b"Morb_00", b"74", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {371: 22, 372: 12, 377: 24, 375: 8, 378: 23, 385: 22, 386: 22, 387: 22, 388: 22, 389: 22, 390: 22, 408: 10, 409: 4, 410: 11, 411: 28, 412: 33, 413: 1}),
    43: (b"Morb_00", b"75", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {371: 22, 372: 12, 377: 24, 375: 8, 378: 23, 385: 22, 386: 22, 387: 22, 388: 22, 389: 22, 390: 22, 408: 10, 409: 4, 410: 11, 411: 28, 412: 33, 413: 1}),
    44: (b"Morb_00", b"78", b"araignee", b"ARG_Araignee", "proxy", {348: 24, 349: 15, 350: 16, 351: 12, 352: 12, 353: 19, 354: 7, 355: 23, 356: 7, 357: 8, 358: 13}),
    45: (b"Morb_00", b"79", b"araignee", b"ARG_Araignee", "proxy", {348: 24, 349: 15, 350: 16, 351: 12, 352: 12, 353: 19, 354: 7, 355: 23, 356: 7, 357: 8, 358: 13}),
    46: (b"Morb_00", b"80", b"araignee", b"ARG_Araignee", "proxy", {348: 24, 349: 15, 350: 16, 351: 12, 352: 12, 353: 19, 354: 7, 355: 23, 356: 7, 357: 8, 358: 13}),
    47: (b"Morb_10", b"20", b"tonneau_vase", b"OLD_tonneau_res", "platform", {313: 95}),
    48: (b"Morb_10", b"21", b"tonneau_vase", b"OLD_tonneau_vas", "platform", {313: 95, 314: 1, 315: 1, 316: 95}),
    49: (b"Morb_10", b"22", b"tonneau_vase", b"OLD_tonneau_res", "platform", {313: 95}),
    50: (b"Morb_10", b"26", b"ponton", b"OLD_ponton", "platform", {332: 1, 333: 91, 334: 1, 335: 32, 336: 1, 337: 32, 338: 97, 339: 1, 340: 32, 341: 91, 342: 91, 343: 32, 344: 1}),
    51: (b"Morb_10", b"27", b"ponton", b"OLD_ponton", "platform", {332: 1, 333: 91, 334: 1, 335: 32, 336: 1, 337: 32, 338: 97, 339: 1, 340: 32, 341: 91, 342: 91, 343: 32, 344: 1}),
    52: (b"Morb_10", b"28", b"tonneau_vase", b"OLD_tonneau_vas", "platform", {313: 95, 314: 1, 315: 1, 316: 95}),
    53: (b"Morb_10", b"29", b"tonneau_vase", b"OLD_tonneau_res", "platform", {313: 95}),
    54: (b"Morb_10", b"36", b"tonneau_vase", b"OLD_tonneau_res", "platform", {313: 95}),
    55: (b"Morb_10", b"42", b"tonneau_vase", b"OLD_tonneau_res", "platform", {313: 95}),
    56: (b"Morb_10", b"47", b"tonneau_vase", b"OLD_tonneau_res", "platform", {313: 95}),
    57: (b"Morb_10", b"49", b"tonneau_vase", b"OLD_tonneau_res", "platform", {313: 95}),
    58: (b"Morb_10", b"56", b"tonneau_vase", b"OLD_tonneau_vas", "platform", {313: 95, 314: 1, 315: 1, 316: 95}),
    59: (b"Morb_10", b"81", b"porte_bois", b"CEB_porte_bois", "panel", {418: 1, 419: 23}),
    60: (b"Morb_10", b"104", b"araignee", b"ARG_Araignee", "proxy", {422: 24, 423: 15, 424: 16, 425: 12, 426: 12, 427: 19, 428: 7, 429: 23, 430: 7, 431: 8, 432: 13}),
    61: (b"Nave_10", b"175", b"interrupteur", b"OLD_interrupteu", "platform", {339: 1, 340: 13, 341: 1, 342: 1, 338: 3, 343: 7, 344: 8}),
    62: (b"Nave_15", b"123", b"interrupteur", b"OLD_interrupteu", "platform", {402: 1, 403: 13, 404: 1, 405: 1, 401: 3, 406: 7, 407: 8}),
    63: (b"Nave_15", b"124", b"interrupteur", b"OLD_interrupteu", "platform", {402: 1, 403: 13, 404: 1, 405: 1, 401: 3, 406: 7, 407: 8}),
    64: (b"Plum_00", b"37", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {369: 22, 370: 12, 375: 24, 373: 8, 376: 23, 377: 2, 378: 8, 379: 11, 380: 8, 382: 13, 383: 22, 384: 22, 385: 22, 386: 22, 387: 22, 388: 22, 393: 1, 397: 17, 406: 10, 407: 4, 408: 11, 409: 28, 410: 33, 411: 1, 420: 2, 371: 18}),
    65: (b"Plum_00", b"38", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {369: 22, 370: 12, 375: 24, 373: 8, 376: 23, 377: 2, 378: 8, 379: 11, 380: 8, 382: 13, 383: 22, 384: 22, 385: 22, 386: 22, 387: 22, 388: 22, 393: 1, 397: 17, 406: 10, 407: 4, 408: 11, 409: 28, 410: 33, 411: 1, 420: 2, 371: 18}),
    66: (b"Plum_00", b"77", b"pirate_sbire", b"FRH_sbire_gnak", "proxy", {369: 22, 370: 12, 375: 24, 373: 8, 376: 23, 377: 2, 378: 8, 379: 11, 380: 8, 382: 13, 383: 22, 384: 22, 385: 22, 386: 22, 387: 22, 388: 22, 393: 1, 397: 17, 406: 10, 407: 4, 408: 11, 409: 28, 410: 33, 411: 1, 420: 2, 371: 18}),
    67: (b"Plum_20", b"30", b"araignee", b"ARG_Araignee", "proxy", {338: 24, 339: 15, 340: 16, 341: 12, 342: 12, 343: 19, 344: 7, 345: 23, 346: 7, 347: 8, 348: 13}),
    68: (b"Plum_20", b"43", b"araignee", b"ARG_Araignee", "proxy", {338: 24, 339: 15, 340: 16, 341: 12, 342: 12, 343: 19, 344: 7, 345: 23, 346: 7, 347: 8, 348: 13}),
    69: (b"Plum_20", b"50", b"araignee", b"ARG_Araignee", "proxy", {338: 24, 339: 15, 340: 16, 341: 12, 342: 12, 343: 19, 344: 7, 345: 23, 346: 7, 347: 8, 348: 13}),
    70: (b"Rodeo_40", b"117", b"interrupteur", b"OLD_interrupteu", "platform", {507: 1, 508: 13, 509: 1, 510: 1, 506: 3, 511: 7, 512: 8}),
    71: (b"Rodeo_40", b"119", b"interrupteur", b"OLD_interrupteu", "platform", {507: 1, 508: 13, 509: 1, 510: 1, 506: 3, 511: 7, 512: 8}),
    72: (b"Seat_11", b"54", b"plate_helice", b"JEZ_plateHelice", "platform", {374: 1, 375: 40}),
    73: (b"Ski_60", b"51", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {383: 22, 384: 12, 389: 24, 387: 8, 390: 23, 397: 22, 398: 22, 399: 22, 400: 22, 401: 22, 402: 22, 420: 10, 421: 4, 422: 11, 423: 28, 424: 33, 425: 1}),
    74: (b"Vulca_10", b"27", b"matos_volcan", b"OLD_pf_volcan", "platform", {342: 39, 344: 1}),
    75: (b"Vulca_10", b"28", b"matos_volcan", b"OLD_pf_volcan", "platform", {342: 39, 344: 1}),
    76: (b"Vulca_10", b"29", b"matos_volcan", b"OLD_pf_volcan", "platform", {342: 39, 344: 1}),
    77: (b"Vulca_10", b"30", b"matos_volcan", b"OLD_pf_volcan", "platform", {342: 39, 344: 1}),
    78: (b"Vulca_10", b"31", b"matos_volcan", b"OLD_pf_volcan", "platform", {342: 39, 344: 1}),
    79: (b"Vulca_10", b"32", b"matos_volcan", b"OLD_pf_volcan", "platform", {342: 39, 344: 1}),
    80: (b"Vulca_10", b"89", b"matos_volcan", b"OLD_pf_volcan", "platform", {342: 39, 344: 1}),
    81: (b"Water_10", b"31", b"porte_bois", b"CEB_porte_bois", "panel", {372: 1, 373: 23}),
    82: (b"Water_10", b"34", b"pirate_sbire", b"ARG_SimpleSbire", "proxy", {312: 22, 313: 12, 318: 24, 316: 8, 319: 23, 326: 22, 327: 22, 328: 22, 329: 22, 330: 22, 331: 22, 349: 10, 350: 4, 351: 11, 352: 28, 353: 33, 354: 1}),
    83: (b"Water_10", b"35", b"porte_bois", b"CEB_porte_bois", "panel", {372: 1, 373: 23}),
    84: (b"Whale_00", b"94", b"interrupteur", b"OLD_interrupteu", "platform", {405: 1, 406: 13, 407: 1, 408: 1, 404: 3, 409: 7, 410: 8}),
    85: (b"Whale_00", b"95", b"interrupteur", b"OLD_interrupteu", "platform", {405: 1, 406: 13, 407: 1, 408: 1, 404: 3, 409: 7, 410: 8}),
    86: (b"Astro_00", b"20", b"porte", b"OLD_porte", "door", {325: 1, 327: 1, 328: 20, 326: 20, 329: 1, 330: 20}),
    87: (b"Bast_10", b"64", b"porte", b"CHR_Porte", "door", {356: 1, 357: 20, 358: 1, 359: 20}),
    88: (b"Bast_20", b"32", b"porte", b"CHR_Porte", "door", {375: 1, 376: 20, 377: 1, 378: 20}),
    89: (b"Cask_10", b"50", b"porte", b"OLD_porte", "door", {354: 1, 356: 1, 357: 20, 355: 20, 358: 1, 359: 20}),
    90: (b"Cask_30", b"35", b"porte", b"OLD_porte", "door", {330: 1, 332: 1, 333: 20, 331: 20, 334: 1, 335: 20}),
    91: (b"GLob_20", b"26", b"porte", b"CHR_Porte", "door", {335: 1, 336: 20, 337: 1, 338: 20}),
    92: (b"Morb_20", b"19", b"porte", b"OLD_porte", "door", {344: 1, 346: 1, 347: 20, 345: 20, 348: 1, 349: 20}),
    93: (b"Rodeo_10", b"26", b"porte", b"CHR_Porte", "door", {390: 1, 391: 20, 392: 1, 393: 20}),
    94: (b"Rodeo_40", b"60", b"porte", b"CHR_Porte", "door", {440: 1, 441: 20, 442: 1, 443: 20}),
    95: (b"Seat_11", b"24", b"porte", b"OLD_porte", "door", {319: 1, 321: 1, 322: 20, 320: 20, 323: 1, 324: 20}),
    96: (b"Bast_20", b"22", b"porte_bois", b"CEB_porte_bois", "wood", {309: 23}),
    97: (b"Bast_20", b"24", b"porte_bois", b"CEB_porte_bois", "wood", {309: 23}),
    99: (b"Bast_20", b"115", b"murfy", b"SDZ_MurfyAOJ", "guide", {430: 8, 431: 16, 432: 6}),
    100: (b"Learn_60", b"49", b"murfy", b"SDZ_MurfyAOJ", "guide", {384: 8, 385: 16, 386: 6}),
    101: (b"Plum_00", b"114", b"murfy", b"SDZ_MurfyAOJ", "guide", {438: 8, 439: 16, 440: 6}),
    102: (b"Rodeo_10", b"43", b"murfy", b"SDZ_MurfyAOJ", "guide", {415: 8, 416: 16, 417: 6}),
    103: (b"Water_10", b"91", b"murfy", b"SDZ_MurfyAOJ", "guide", {390: 8, 391: 16, 392: 6}),
    104: (b"Water_10", b"92", b"murfy", b"SDZ_MurfyAOJ", "guide", {390: 8, 391: 16, 392: 6}),
    105: (b"Water_20", b"56", b"murfy", b"SDZ_MurfyAOJ", "guide", {332: 8, 333: 16, 334: 6}),
    106: (b"Whale_05", b"48", b"murfy", b"SDZ_MurfyAOJ", "guide", {361: 8, 362: 16, 363: 6}),
    98: (b"Bast_20", b"56", b"porte_bois", b"CEB_porte_bois", "hatch", {309: 23}),
    107: (b"Bast_20", b"27", b"pirate_sbire", b"OLD_SBIRE_shoot", "guard", {322: 2, 325: 1, 323: 1, 328: 1, 326: 1, 329: 1, 330: 1, 331: 1, 332: 1, 333: 2, 334: 1, 335: 1, 336: 1, 337: 1, 338: 1, 339: 1, 340: 1, 341: 1, 342: 1, 343: 1, 344: 1, 345: 1, 346: 1, 347: 1, 348: 1, 349: 1, 350: 1, 359: 1, 360: 1, 361: 1, 362: 1, 364: 1, 365: 1, 366: 2, 367: 1, 368: 1, 369: 1, 370: 1, 371: 1, 372: 1, 373: 1}),
    108: (b"Bast_20", b"81", b"pirate_sbire", b"OLD_SBIRE_shoot", "guard", {322: 2, 325: 1, 323: 1, 328: 1, 326: 1, 329: 1, 330: 1, 331: 1, 332: 1, 333: 2, 334: 1, 335: 1, 336: 1, 337: 1, 338: 1, 339: 1, 340: 1, 341: 1, 342: 1, 343: 1, 344: 1, 345: 1, 347: 1, 348: 1, 349: 1, 350: 1, 359: 1, 360: 1, 361: 1, 362: 1, 364: 1, 365: 1, 366: 2, 367: 1, 368: 1, 369: 1, 370: 1, 371: 1, 372: 1, 373: 1}),
}

ACTOR_POSE = re.compile(rb"P1:([1-9][0-9]{0,4}):([1-9][0-9]{0,4}):([1-9][0-9]{0,4})")


def actor_pose_level(uid, family, model, flags, hp, maximum, xyz):
    """Check optional display metadata independently of the interaction byte."""
    m = ACTOR_POSE.fullmatch(xyz[-1])
    if not m or not all(map(byte_value, (flags, hp, maximum))) or int(flags) & 23 != 6:
        return None
    site, clip, number = map(int, m.groups())
    if site not in ACTOR_POSES:
        return None
    level, actor, group, label, kind, clips = ACTOR_POSES[site]
    if (uid, family, model) != (actor, group, label) or number > clips.get(clip, 0):
        return None
    if kind == "guide" and (int(flags) not in (14, 46) or int(hp) != 3 or int(maximum) != 3 or len(xyz) != 4):
        return None
    if kind == "guard":  # the number is the first or second state that uses the clip
        return level if int(hp) <= 3 and int(maximum) == 3 and (len(xyz) == 4 or (
            uid == b"81" and len(xyz) == 5 and xyz[3] in (b"1", b"3"))) else None
    if kind == "hatch" and int(flags) not in (14, 46):
        return None
    if kind == "wood" and int(flags) not in (14, 46):
        return None
    if kind in ("door", "wood", "hatch"):
        if int(hp) or int(maximum) or len(xyz) != 4:
            return None
    elif int(flags) & 128:
        return None
    if kind == "proxy" and not 0 < int(hp) <= int(maximum):
        return None
    if len(xyz) == 5:
        allowed = (1, 3, 96, 97, 99) if group == b"interrupteur" else (96,)
        if kind != "platform" or not byte_value(xyz[3]) or int(xyz[3]) not in allowed:
            return None
    return level


# The exact personal ID and canonical coordinate string together are unique
# across the PC inventory. One WORLD cannot mix marker and pose levels.
MARKER_PARENTS = {
    (b"36", b"50.1047,85.3296,-12.3591"): b"Bast_10",
    (b"40", b"27.4493,-26.58,-25.5739"): b"Bast_10",
    (b"54", b"98.3022,42.0926,-40.8808"): b"Bast_10",
    (b"75", b"48.3276,43.207,-79.8625"): b"Bast_20",
    (b"76", b"97.334,-23.6226,2.64831"): b"Bast_20",
    (b"99", b"60.4403,-32.9494,-79.5152"): b"Bast_20",
    (b"30", b"183.856,-59.7911,-47.6558"): b"Bast_22",
    (b"46", b"79.6577,-2.73745,-2.17379"): b"Cask_10",
    (b"74", b"267.533,-35.0114,-7.80188"): b"Cask_10",
    (b"55", b"-39.7015,54.952,20.5494"): b"Cask_30",
    (b"56", b"-18.5147,-257.334,14.4728"): b"Cask_30",
    (b"59", b"-34.4083,123.308,39.9847"): b"Chase_10",
    (b"85", b"-35.894,-49.81,24.8934"): b"Chase_10",
    (b"114", b"105.729,72.009,20.8554"): b"Chase_10",
    (b"115", b"107.763,103.866,32.5158"): b"Chase_10",
    (b"124", b"-52.4707,28.2585,41.2366"): b"Chase_10",
    (b"40", b"-70.7101,131.385,-14.8307"): b"Chase_22",
    (b"65", b"14.9973,167.431,-16.0911"): b"Chase_22",
    (b"84", b"-20.6113,97.2009,-13.8021"): b"Chase_22",
    (b"19", b"-15407.4,3403.11,-7295.43"): b"Earth_10",
    (b"36", b"-15799.7,3410.15,-7283.14"): b"Earth_10",
    (b"37", b"-15781.2,3428.09,-7259.49"): b"Earth_10",
    (b"38", b"-15517.7,3436.31,-7300.78"): b"Earth_10",
    (b"80", b"-15579.7,3382.32,-7294.68"): b"Earth_20",
    (b"81", b"-15513.1,3443.91,-7331.76"): b"Earth_20",
    (b"82", b"-15363.2,3474.2,-7421.76"): b"Earth_20",
    (b"58", b"-15320,3361.01,-7411.57"): b"Earth_30",
    (b"59", b"-15297.4,3405.76,-7407.62"): b"Earth_30",
    (b"60", b"-15239.9,3346.24,-7426.19"): b"Earth_30",
    (b"56", b"16730.6,-3356.8,-18582.5"): b"GLob_10",
    (b"76", b"16807.2,-3390.75,-18568.5"): b"GLob_10",
    (b"58", b"16819.3,-3311.48,-18556.4"): b"GLob_20",
    (b"55", b"15.8664,55.517,56.8951"): b"Helic_10",
    (b"65", b"178.597,72.8838,54.0401"): b"Helic_10",
    (b"66", b"409.788,113.214,50.0817"): b"Helic_10",
    (b"67", b"712.632,193.221,-25.2409"): b"Helic_10",
    (b"77", b"2.30135,-1.30315,3.99327"): b"Helic_10",
    (b"40", b"1.18698,-483.713,203.599"): b"Helic_20",
    (b"34", b"172.37,283.909,-1.0711"): b"Ile_10",
    (b"47", b"-28.0112,224.185,-2.82646"): b"Learn_30",
    (b"48", b"-97.0534,270.092,1.94843"): b"Learn_30",
    (b"38", b"-177.334,498.39,12.4137"): b"Learn_31",
    (b"77", b"-163.904,632.174,9.75659"): b"Learn_31",
    (b"37", b"117.165,218.392,15.6294"): b"Learn_40",
    (b"50", b"8.56655,175.369,-0.014498"): b"Learn_40",
    (b"51", b"38.4577,48.7546,24.7946"): b"Learn_40",
    (b"78", b"109.266,211.747,66.5856"): b"Learn_40",
    (b"48", b"-45.5013,179.568,-29.6951"): b"Learn_60",
    (b"34", b"-124.404,6.49755,37.3089"): b"Mine_10",
    (b"43", b"19.9519,-266.126,-114.217"): b"Morb_00",
    (b"46", b"23.3489,-446.398,-132.322"): b"Morb_00",
    (b"59", b"-58.9467,-129.633,-65.7496"): b"Morb_00",
    (b"60", b"114.729,-161.611,-93.5098"): b"Morb_00",
    (b"61", b"19.3234,-107.913,-66.2154"): b"Morb_00",
    (b"62", b"18.9199,-185.799,-94.8801"): b"Morb_00",
    (b"73", b"-2.62583,51.2961,-96.4291"): b"Morb_00",
    (b"62", b"-13581.9,4856.27,13325.1"): b"Morb_10",
    (b"64", b"-13714.7,4933,13347.7"): b"Morb_10",
    (b"68", b"-13516.6,5011.43,13287.6"): b"Morb_10",
    (b"79", b"-13159.3,4873.96,13293.9"): b"Morb_10",
    (b"92", b"-13712.2,5177.22,13319.3"): b"Morb_10",
    (b"110", b"-13487.3,4940.11,13322.5"): b"Morb_10",
    (b"135", b"-13975.3,4821.26,13356.1"): b"Morb_10",
    (b"136", b"-13594.9,5032.63,13317.2"): b"Morb_10",
    (b"137", b"-13164.6,4865.11,13308.2"): b"Morb_10",
    (b"41", b"-19340.5,3793.51,12646.5"): b"Morb_20",
    (b"146", b"-73.9665,59.9968,2.25389"): b"Nave_10",
    (b"147", b"-134.497,162.335,-0.169613"): b"Nave_10",
    (b"161", b"-170.223,79.9902,-2.38267"): b"Nave_10",
    (b"83", b"-3.59853,3.73662,55.8759"): b"Nave_15",
    (b"84", b"-11.1003,-0.302946,120.863"): b"Nave_15",
    (b"103", b"-19.2593,-8.27579,18.6221"): b"Nave_15",
    (b"102", b"-88.3827,-276.877,-294.996"): b"Nave_20",
    (b"103", b"35.8745,-486.834,-360.942"): b"Nave_20",
    (b"104", b"-194.348,-89.0554,-38.3917"): b"Nave_20",
    (b"64", b"-196.698,52.2742,-28.755"): b"Plum_00",
    (b"65", b"-93.732,-12.9324,-22.819"): b"Plum_00",
    (b"66", b"-119.653,143.798,-43.9936"): b"Plum_00",
    (b"72", b"93.6885,-31.2283,-32.2522"): b"Plum_00",
    (b"134", b"-278.799,210.987,18.8606"): b"Plum_00",
    (b"143", b"-208.121,118.743,-15.3766"): b"Plum_00",
    (b"93", b"-1.70974,-212.55,-194.223"): b"Plum_10",
    (b"94", b"227.99,-112.469,-145.388"): b"Plum_10",
    (b"112", b"160.093,-112.153,-122.722"): b"Plum_10",
    (b"205", b"6.72074,-32,-190.114"): b"Plum_10",
    (b"33", b"-154.697,221.487,-13.5001"): b"Plum_20",
    (b"34", b"-207.205,192.968,0.459356"): b"Plum_20",
    (b"35", b"-200.426,110.075,-2.22808"): b"Plum_20",
    (b"51", b"-33.4364,164.401,-13.2674"): b"Plum_20",
    (b"52", b"-9.44191,39.4253,-32.0739"): b"Plum_20",
    (b"53", b"-51.922,191.493,-26.0519"): b"Plum_20",
    (b"109", b"16.9595,-0.762897,-41.6385"): b"Plum_20",
    (b"45", b"130.928,-19.4577,-6.85203"): b"Rodeo_10",
    (b"41", b"65.3455,-103.898,14.8692"): b"Seat_10",
    (b"53", b"236.997,-401.447,-199.046"): b"Seat_11",
    (b"50", b"4.12974,-21.8817,-27.7488"): b"Ski_10",
    (b"64", b"-246.985,-39.7919,-92.6463"): b"Vulca_10",
    (b"65", b"-224.257,7.30328,-211.292"): b"Vulca_10",
    (b"71", b"-29.1234,-136.231,-92.9434"): b"Vulca_10",
    (b"72", b"-260.67,87.1883,-208.249"): b"Vulca_10",
    (b"73", b"-404.193,171.411,-206.49"): b"Vulca_10",
    (b"74", b"-317.287,-46.5716,-191.924"): b"Vulca_10",
    (b"78", b"-184.229,-43.3432,-96.6995"): b"Vulca_10",
    (b"88", b"-308.603,155.192,-194.405"): b"Vulca_10",
    (b"92", b"21.6173,-16.2994,-96.9924"): b"Vulca_10",
    (b"42", b"-70.0126,132.292,-28.2359"): b"Vulca_20",
    (b"56", b"-404.599,377.22,-536.602"): b"Vulca_20",
    (b"57", b"-580.237,365.339,-536.553"): b"Vulca_20",
    (b"58", b"-374.793,336.673,-536.674"): b"Vulca_20",
    (b"64", b"-338.877,298.668,-536.719"): b"Vulca_20",
    (b"26", b"-55.624,-199.859,-21.8571"): b"Water_10",
    (b"30", b"368.935,-276.584,-475.056"): b"Water_20",
    (b"87", b"23.8006,-492.075,-0.384445"): b"Whale_00",
    (b"88", b"68.8943,-485.408,-2.75875"): b"Whale_00",
    (b"54", b"32.0213,-259.435,-16.8876"): b"Whale_05",
    (b"28", b"15937.2,-13132.3,-3658.9"): b"Whale_10",
}


def marker_level(entry, tick):
    parent, sep, data = entry.partition(b",M1:")
    fields = parent.split(b",", 6)
    if not sep or len(fields) != 7:
        return None
    uid, family, model, flags, hp, maximum, xyz = fields
    level = MARKER_PARENTS.get((uid, xyz))
    if (level is None or family != b"GenCheckpoint" or model != b"CHR_CheckP"
            or hp != b"0" or maximum != b"0"):
        return None
    if re.fullmatch(rb"H:[1-9][0-9]{0,9}", data):
        if flags in (b"14", b"46", b"10", b"42") and int(data[2:]) <= tick:
            return level
    elif (flags in (b"14", b"46") and data != b"V:32768:32768:32768"
          and re.fullmatch(rb"V(?::[1-9][0-9]{0,4}){3}", data)
          and max(map(int, data[2:].split(b":"))) <= 65535):
        return level
    return None


def valid_marker(entry, tick):
    return marker_level(entry, tick) is not None


def valid_world(fields, tick=0xffffffff):
    pose_level, poses, markers = None, 0, 0
    hp1, hp2, count, truncated, *entities = fields
    if not all(v == b"-1" or byte_value(v) for v in (hp1, hp2)):
        return False
    if (not count.isdigit() or len(count) > 3 or not int(count) == len(entities) <= 192
            or truncated not in (b"0", b"1")):
        return False
    seen = set()
    for entry in entities:
        uid, family, model, flags, hp, maximum, *xyz = entry.split(b",")
        if len(xyz) == 4 and xyz[-1].startswith(b"S1:"):
            if not re.fullmatch(rb"S1:[1-9][0-9]{0,2}:[0-9]{1,4}:[0-9]{1,2}:[0-9]{1,4}", xyz.pop()):
                return False
        elif b",M1:" in entry:
            level = marker_level(entry, tick)
            markers += 1
            if truncated != b"0" or markers > 9 or not level or pose_level not in (None, level):
                return False
            pose_level = level
            xyz.pop()
        elif len(xyz) in (4, 5) and xyz[-1].startswith(b"P1:"):
            level = actor_pose_level(uid, family, model, flags, hp, maximum, xyz)
            poses += 1
            if (not level or truncated != b"0" or poses > 20 or len(entry)+1 > 127
                    or (pose_level and pose_level != level)):
                return False
            pose_level = level
            xyz.pop()
        if len(xyz) == 4:
            detail = xyz.pop()
            if byte_value(detail):
                value = int(detail)
                # 1..4 = held, 6 = script activation state, 8 = released fixed object.
                if (not value or value >> 4 not in (0, 1, 2, 3, 4, 6, 8) or
                        (value >> 4 == 6 and (not byte_value(flags) or int(flags) & 7 not in (0, 6))) or
                        (value & 2 and not value & 1) or (value & 8 and not value & 4)):
                    return False
            elif not valid_cast_pose(uid, family, model, flags, detail):
                return False
        if (not uid.isdigit() or len(uid) > 7 or not 1 <= int(uid) <= 1000000
                or not all(map(byte_value, (flags, hp, maximum)))
                or int(uid) in seen or not NAME.fullmatch(family) or not NAME.fullmatch(model)
                or not coordinates(xyz, 1e6)):
            return False
        seen.add(int(uid))
    return not (poses or markers) or sum(len(entry)+1 for entry in entities) <= MAX_LINE-64


def valid_platform(fields):
    """Two quantised axes, optionally followed by a four-seat rider mask."""
    count, *entries = fields
    if not (count.isdigit() and len(count) <= 3 and int(count) == len(entries) <= 160):
        return False
    seen = set()
    occupied = 0
    for entry in entries:
        uid, *axes = entry.split(b",")
        if len(axes) == 7:
            tag = axes.pop()
            if not re.fullmatch(rb"R(?:[0-9]|1[0-5])", tag):
                return False
            mask = int(tag[1:])
            if mask & occupied:
                return False
            occupied |= mask
        if (not uid.isdigit() or len(uid) > 7 or not 1 <= int(uid) <= 1000000
                or int(uid) in seen or len(axes) != 6
                or not all(AXIS.fullmatch(v) and abs(int(v)) <= 32767 for v in axes)):
            return False
        seen.add(int(uid))
    return True


def valid_extra(fields):
    """Two fixed records for seats 3 and 4, zero-filled when absent."""
    if len(fields) != 11 or fields[0] not in (b"0", b"4", b"8", b"12"):
        return False
    mask = int(fields[0])
    for bit, offset in ((4, 1), (8, 6)):
        xyz = fields[offset:offset + 3]
        hp, maximum = fields[offset + 3:offset + 5]
        if not coordinates(xyz) or not byte_value(hp) or not byte_value(maximum):
            return False
        if int(hp) > int(maximum):
            return False
        if not mask & bit and (any(map(float, xyz)) or int(hp) or int(maximum)):
            return False
    return True


# One-based actor, native family and model. The two Astro visits share a
# wire tuple, so the tuple cannot identify a visit, even on a baseline.
SHELL_MAPS = {
    b"rodeo_10": (19, 13, 18), b"rodeo_40": (34, 16, 22), b"rodeo_60": (15, 11, 14),
    b"whale_05": (23, 15, 21), b"ile_10": (17, 12, 16), b"plum_20": (110, 27, 39),
    b"astro_00": (14, 11, 13), b"astro_10": (14, 11, 13),
}
VEHICLE_MAPS = {
    **SHELL_MAPS, b"ski_10": (27, 14, 18), b"ski_60": (36, 20, 26),
    b"mine_10": (19, 14, 18), b"rhop_10": (24, 17, 22), b"bonux": (13, 10, 12),
}


def valid_vehicle(fields):
    """One published vehicle or an explicit all-zero inactive record."""
    if len(fields) != 19:
        return False
    header, xyz, axes = fields[:7], fields[7:10], fields[10:16]
    animation, hp, maximum = fields[16:]
    if (not all(v.isdigit() and len(v) <= 10 and int(v) <= 0xffffffff
                for v in (*header, animation))
            or not coordinates(xyz)
            or not all(AXIS.fullmatch(v) and abs(int(v)) <= 32767 for v in axes)
            or not byte_value(hp) or not byte_value(maximum) or int(hp) > int(maximum)):
        return False
    uid, family, model, phase, pilot, owner, passengers = map(int, header)
    if phase == 0:
        return not any(map(float, fields))
    # Ski_10 and Ski_60 report only an installed driver. The stationary
    # skier and the serpent remain ordinary map entities before the swap.
    if (uid, family, model) in ((27, 14, 18), (36, 20, 26)):
        if phase != 2:
            return False
    elif (uid, family, model) == (19, 14, 18):
        # Mine's ship remains installed during its zero-HP crash animation.
        if phase != 2 or int(maximum) != 60:
            return False
    elif (uid, family, model) == (24, 17, 22):
        # Rhop_10 uses the fixed adult's HP. Only the installed, living
        # vehicle can describe normal flight; the cinematic double cannot.
        if phase != 2 or not int(hp) or int(maximum) > 110:
            return False
    elif (uid, family, model) == (13, 10, 12):
        if phase != 2:  # the race, while it can be run
            return False
    elif (uid, family, model) not in SHELL_MAPS.values():
        return False
    # Match the native two-axis unpacker. A malformed basis must not
    # become a valid baseline with a different orientation on reconnect.
    x, y = tuple(map(int, axes[:3])), tuple(map(int, axes[3:]))
    norm = 32767**2
    if (any(abs(sum(v*v for v in axis)-norm) >= .002*norm for axis in (x,y)) or
            abs(sum(a*b for a,b in zip(x,y))) >= .002*norm):
        return False
    if not (pilot or owner or passengers):
        return phase in (1, 3)
    return (phase in (2, 3) and 1 <= pilot <= 4 and owner != 0
            and passengers <= 15 and not passengers & (1 << (pilot - 1)))


# Complete presentation snapshot: SUN_basic (1) or thrown keg (2).
# Positions are integer thousandths. One fixed source may have multiple serials.
FIRE1_RECORD = re.compile(
    rb"([1-9][0-9]{0,9}):([1-9][0-9]{0,4}):[12]"
    rb"(?::(?:0|-?(?:[1-9][0-9]{0,7}|100000000))){3}")


def valid_fire1(seq, fields):
    # frame_key has already bounded the positive uint32 tick.
    count = len(fields) - 1
    if seq.startswith(b"0") or not 0 <= count <= 16 or fields[0] != str(count).encode():
        return False
    seen = set()
    for record in fields[1:]:
        match = FIRE1_RECORD.fullmatch(record)
        if not match:
            return False
        serial, source = map(int, match.groups())
        if serial > 0xffffffff or source > 65535 or serial in seen:
            return False
        seen.add(serial)
    return True


def valid_air(fields):
    """Four owner/socket/whole-points/limit tuples. Zero tank != absent."""
    if len(fields) != 16 or not all(v.isdigit() and len(v) <= 10 for v in fields):
        return False
    seen = set()
    for i in range(0, 16, 4):
        owner, generation, points, limit = map(int, fields[i:i+4])
        if not (owner or generation or points or limit):
            continue
        if (not 0 < owner <= generation <= 0xffffffff or limit != 300 or points >= limit
                or owner in seen or generation in seen):
            return False
        seen.update((owner, generation))
    return bool(seen)


def valid_movie(tick, fields):
    """Optional CAST is a full snapshot. Jano retains its own choice grammar."""
    if len(fields) < 3 or not all(v.isdigit() and len(v) <= 10 for v in fields[:3]):
        return False
    token, movie, start = map(int, fields[:3])
    if not (1 <= token <= tick and 1 <= movie <= 65536 and 1 <= start <= tick):
        return False
    if len(fields) == 3:
        return True  # Preserve the legacy frame grammar; the relay checks visit and start.
    if token > start:
        return False
    if movie == 65:
        return (len(fields) == 5 and fields[1] == b"65"
                and fields[3] in (b"0", b"1", b"2", b"3", b"4") and fields[4] in (b"12", b"14"))
    count = len(fields) - 5
    if not (1 <= count <= MAX_CAST and fields[3] == b"CAST" and fields[4] == str(count).encode()):
        return False
    seen = set()
    for pair in fields[5:]:
        match = CAST_PAIR.fullmatch(pair)
        if not match:
            return False
        actor, pose = map(int, match.groups())
        # oso_pack_anim allows clip zero. The low word is a one-based frame.
        if actor > 65536 or actor in seen or pose > 0xffffffff or not (pose & 0xffff):
            return False
        seen.add(actor)
    return True


GUIDE_SITES = {
    5: (54, 9, 14, 22, (7.414404, 311.96536, -6.992869)),
    6: (79, 7, 78, 25, (-12.473845, 291.51535, -8.915973)),
    7: (63, 3, 14, 15, (27.174505, 190.54454, -8.692521)),
}


def valid_guide(seq, fields):
    if (len(fields) != 9 or not all(re.fullmatch(rb"[1-9][0-9]{0,9}", n)
                                    and int(n) <= 0xffffffff for n in (seq, *fields[:3]))
            or not all(re.fullmatch(rb"0|-?[1-9][0-9]{0,4}", n)
                       and abs(int(n)) <= 32767 for n in fields[3:])):
        return False
    token, actor, pose = map(int, fields[:3])
    site = GUIDE_SITES.get(token >> 29)
    if (not site or site[0] != actor or not 1 <= (token >> 24 & 31) <= site[1]
            or not token & 0xffffff or pose >> 16 != 388 or not 1 <= (pose & 65535) <= 8):
        return False
    x, y = tuple(map(int, fields[3:6])), tuple(map(int, fields[6:]))
    norm = 32767**2
    return (all(abs(sum(v*v for v in axis)-norm) < .002*norm for axis in (x, y))
            and abs(sum(a*b for a, b in zip(x, y))) < .002*norm)


def guide_pair(tick, records, world):
    """Only a complete validated host snapshot can contribute a companion."""
    guide = records.get(b"GUIDE")
    if (not guide or b"MOVIE" in records or
            not {b"SCENE", b"OWNERS", b"LIFE", b"EGATE", b"STATE"} <= records.keys()
            or frame_key(guide) != (b"GUIDE", tick) or frame_key(world) != (b"WORLD", tick)):
        return None
    _, seq, token, actor, *_ = guide.split()
    if (records[b"SCENE"].split() != [b"SCENE", seq, token] or
            records[b"EGATE"].split() != [b"EGATE", seq, b"0"] or
            records[b"STATE"].split()[5] != b"1"):
        return None
    _, at, _, _, _, partial, *items = world.split()
    if (seq != at or partial != b"0" or b",P1:" in world or
            any(len(row)+1 > 127 for row in items) or sum(len(row)+1 for row in items) > MAX_LINE-64):
        return None
    axes = records.get(b"PLATFORM")
    if axes and any(int(item.split(b",", 1)[0]) == int(actor) for item in axes.split()[3:]):
        return None
    _, _, flags, radius, origin = GUIDE_SITES[int(token) >> 29]
    for row in items:
        if row.startswith(actor+b","):
            fields = row.split(b",")
            if (len(fields) == 9 and fields[1:3] == [b"murfy", b"SDZ_MurfyAOJ"] and
                    int(fields[3]) & ~32 == flags and fields[4:6] == [b"3", b"3"] and
                    sum((float(a)-b)**2 for a, b in zip(fields[6:], origin)) <= radius**2):
                return guide
    return None

def drop1(raw):
    """Parse one complete native batch, preserving binary32 bits on the wire."""
    if len(raw) > 400 or not raw.endswith(b"\n"):
        return None
    fields = (raw[:-2] if raw.endswith(b"\r\n") else raw[:-1]).split(b" ")
    if not 6 <= len(fields) <= 15:
        return None
    kind, seq, first, level, count, *items = fields
    if (kind != b"DROP1" or count != str(len(items)).encode() or
            not NAME.fullmatch(level) or
            not all(re.fullmatch(rb"[1-9][0-9]{0,9}", n) for n in (seq, first)) or
            not int(first) <= int(seq) <= 0xffffffff):
        return None
    if __package__:
        from .generated_lums import PROFILES
    else:
        from generated_lums import PROFILES
    level = level.decode("ascii").lower()
    profile = PROFILES.get(level, {})
    keys = set()
    for item in items:
        if not re.fullmatch(rb"[1-9][0-9]{0,3},[15](?:,[0-9a-f]{8}){3}", item):
            return None
        key, weight, *xyz = item.split(b",")
        key = int(key)
        # abs(binary32) <= 1,000,000; also excludes every infinity and NaN.
        if (key in keys or profile.get(key, (0,))[0] != int(weight) or
                any(int(v, 16) & 0x7fffffff > 0x49742400 for v in xyz)):
            return None
        keys.add(key)
    return int(seq), int(first), level, keys


def drop_host(raw):
    """Local-only publication time. Never forward the host clock to guests."""
    if len(raw) > 400:
        return None
    fields = raw.split(b" ", 3)
    if len(fields) != 4 or fields[0] != b"DROPH1":
        return None
    _, tick, stamp, body = fields
    if not re.fullmatch(rb"[1-9][0-9]{0,18}", stamp) or int(stamp) > 0x7fffffffffffffff:
        return None
    wire = b"DROP1 " + tick + b" " + body
    parsed = drop1(wire)
    if parsed:
        return int(stamp), wire, parsed


LESSON_SITES = {
    b"115": (b"Bast_20", 5),
    b"49": (b"Learn_60", 2),
    b"114": (b"Plum_00", 9),
    b"43": (b"Rodeo_10", 3),
    b"91": (b"Water_10", 8),
    b"92": (b"Water_10", 8),
    b"56": (b"Water_20", 4),
    b"48": (b"Whale_05", 4),
}
LESSON_LEVELS = {level.decode("ascii") for level, _ in LESSON_SITES.values()}


def frame_key(raw):
    """Return (kind, tick) only for one complete, finite snapshot."""
    if len(raw) > MAX_LINE or not raw.endswith(b"\n"):
        return None
    try:
        kind, seq, *fields = (raw[:-2] if raw.endswith(b"\r\n") else raw[:-1]).split(b" ")
        if not (seq.isdigit() and len(seq) <= 10 and 1 <= int(seq) <= 4294967295):
            return None
        if kind == b"STATE":
            valid = (len(fields) == 7 and fields[3] in (b"0", b"1")
                     and coordinates(fields[:3]) and coordinates(fields[4:]))
        elif kind == b"WORLD":
            valid = valid_world(fields, int(seq))
        elif kind == b"DROP1":
            valid = drop1(raw) is not None
        elif kind == b"DROPH1":
            valid = drop_host(raw) is not None
        elif kind == b"GUIDE":
            valid = valid_guide(seq, fields)
        elif kind == b"PLATFORM":
            valid = valid_platform(fields)
        elif kind == b"LESSON1":
            valid = (not seq.startswith(b"0") and len(fields) == 4 and
                     fields[0].isdigit() and len(fields[0]) <= 10 and
                     not fields[0].startswith(b"0") and int(fields[0]) <= int(seq) and
                     fields[1] in LESSON_SITES and len(fields[2]) == 1 and fields[2].isdigit() and
                     int(fields[2]) <= LESSON_SITES[fields[1]][1] and
                     (fields[3] == b"0" or (fields[3] == b"1" and
                      int(fields[2]) == LESSON_SITES[fields[1]][1])))
        elif kind == b"FIRE1":
            valid = valid_fire1(seq, fields)
        elif kind == b"AIRDATA":
            valid = valid_air(fields)
        elif kind == b"OWNERS":
            valid = (len(fields) == 4 and
                     all(v.isdigit() and len(v) <= 10 and int(v) <= 0xffffffff
                         for v in fields))
        elif kind == b"ACTIVE":
            valid = len(fields) == 1 and byte_value(fields[0]) and int(fields[0]) <= 15
        elif kind == b"HEADING":
            valid = fields == [b"1"]
        elif kind == b"SAMPLES":
            valid = (len(fields) == 8 and
                     all(v.isdigit() and len(v) <= 10 and
                         int(v) <= (0x7fffffff if i % 2 else 0xffffffff)
                         for i, v in enumerate(fields)) and
                     all(bool(int(g)) == bool(int(s)) for g, s in zip(fields[::2], fields[1::2])))
        elif kind == b"KEYS":
            valid = (len(fields) in (4, 8, 12) and
                     all(v.isdigit() and len(v) <= (5 if i < 8 else 10) and
                         int(v) <= (32767 if i < 4 else 65536 if i < 8 else 0xffffffff)
                         for i, v in enumerate(fields)))
        elif kind == b"EXTRA":
            valid = valid_extra(fields)
        elif kind == b"VEHICLE":
            valid = valid_vehicle(fields)
        elif kind == b"MOVIE":
            valid = valid_movie(int(seq), fields)
        elif kind == b"EGATE":
            valid = len(fields) == 1 and fields[0] in (b"0", b"1")
        elif kind == b"JOINUP":
            # Who may come to whom after a film. Absence means nobody.
            valid = (len(fields) == 3 and re.fullmatch(rb"[1-9][0-9]{0,9}", fields[0]) is not None
                     and fields[1] in (b"1", b"2", b"3", b"4") and re.fullmatch(rb"[1-9]|1[0-5]", fields[2]) is not None
                     and not int(fields[2]) & (1 << (int(fields[1])-1)))
        elif kind == b"SCENE":
            valid = (len(fields) == 1 and fields[0].isdigit()
                     and len(fields[0]) <= 10 and int(fields[0]) <= 0xffffffff)
        elif kind == b"MAXHP":
            valid = len(fields)==2 and all(map(byte_value,fields))
        elif kind == b"CELLS":
            valid = len(fields) == 45 and all(
                v.isdigit() and len(v) <= 10 and int(v) <= 0xffffffff for v in fields)
        elif kind == b"FLAGS":
            # Fixed-order player fields on World/GlobalActorMode. Signed
            # native integers are transported as their unsigned bit pattern.
            limits = (0xffffffff, 1, 255, 255, 1, 1, 0xffffffff)
            valid = len(fields) == len(limits) and all(
                v.isdigit() and len(v) <= 10 and int(v) <= ceiling
                for v, ceiling in zip(fields, limits))
        elif kind == b"CREDIT":
            valid = (len(fields) == 3 and
                     all(v.isdigit() and len(v) <= 5 for v in fields[:2])
                     and sum(map(int, fields[:2])) <= 65536
                     and (fields[2] == b"-1" or (fields[2].isdigit() and len(fields[2]) <= 4
                                               and int(fields[2]) <= 1000)))
        elif kind == b"LIFE":
            valid = (len(fields) in (2, 5) and re.fullmatch(rb"[0-9]|1[0-5]", fields[0])
                     and all(re.fullmatch(rb"[0-9]|10|1[7-9]|2[0-6]|3[3-9]|4[0-2]|49|5[0-8]|6[5-9]|7[0-4]|8[1-4]|9[0-6]", t) for t in fields[1:]))
        else:
            return None
        if valid:
            return kind, int(seq)
    except ValueError:
        pass
    return None
