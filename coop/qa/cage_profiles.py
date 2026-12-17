"""Check the cage allowlist against the installed PC level scripts, read-only.

Run python -B -m qa.cage_profiles from the kit. This checks script predicates
and identities only. It cannot certify a playable route or a saved rescue.
"""
# These hashes are also used by the forest route and portal audits.
LEVELS = {
    "Chase_10": "4a061ff7526a060821fe5d19e6e9b8fbc136e672ba2270664eb79b78e1f50bed",
    "GLob_20": "ac22319e55fd5ed48f78fb94a28782be11c3dc8996703937aed1d1b50f1ce4f7",
    "Learn_10": "be385731b944918920719a1cf2df43db1e62904419e321408cedd057a7ea6b16",
    "Learn_30": "3c338a0d642a61cc280c940c9865452fcff426f626cab931c77dee8b300d6fdb",
    "Learn_31": "4248b5f8d7e1a4b359007b0b5968afeaed151d0446e5d6e2a81ec3f19238905c",
    "Learn_40": "2aefeda8e55caf6d1370f6ec03a165b06b43873c60ac045d0a26fd04b3b4fc38",
    "Learn_60": "9fba68294e6e6fd14d111f774b28d7a5708bb0a9ea49ac20b8f4f9e26d652b47",
    "Morb_10": "537e60bb291c43585bbf5fca46aafd59766c46688563a1ff71ce2ba8726a8f03",
    "Morb_20": "44bf6035fe6d8be89fe68d15484c89a59a870423adfba52010f5e4b93f3bf4aa",
    "Nave_15": "361f3153bd11d6ac26184a72bf028e8f147abcb5df759c60417d9c5dca4cfa57",
    "Nave_20": "e0236a5064fcda5f2f6628027c5c30da28d8cc885955f24100beed9dc2222d30",
    "Plum_00": "1363dee58f7e9bc580c6707fef109c17800755e1c3f4d3690d7b062e0a0c8b78",
    "Plum_10": "cabf231bb1309a84ea1e69a455733fd72e424d7a286ae79b3cf5a1bcc05d3bf7",
    "Whale_10": "277e9ff46ba023af30e0870c535643c1224a9ee440d617a106eb23bce85bb449",
}


def verify():
    from qa.mask_profiles import levels
    from world import rescue_profiles
    return rescue_profiles.verify(levels(), integrated=True)


if __name__ == "__main__":
    profiles = verify()
    print(f"Verified {len(profiles)} fixed cage scripts across {len({r[0] for r in profiles})} maps.")
