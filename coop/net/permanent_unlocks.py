"""One-based World[42] keys verified by qa.unlock_profiles and qa.quest_profiles.

Merge before deriving checkpoints.PERMANENT_KEYS. These are source maps for
observed bits only; neither a visit nor a Lum count grants an award.
"""

PERMANENT_UNLOCKS = {
    "glob_10": frozenset({1143}),  # Globox's shot upgrade, not hero DSG 113
    "nego_10": frozenset({1008, 1010, 1011, 1012}),  # Water, Plum, Helic, Learn
}

# Independent receipts, never a required route or an inferred bundle. In
# particular 1171 can precede either wall and 1120 can first appear on exit.
QUEST_UNLOCKS = {
    "rodeo_40": frozenset({1101, 1102, 1171, 1172}),
    "ski_10": frozenset({966, 1122, 1123}),
    "vulca_20": frozenset({1120}),
}


def with_permanent_unlocks(local_awards):
    """Extend the existing source policy without replacing any local keys."""
    merged = local_awards.copy()
    for profile in (PERMANENT_UNLOCKS, QUEST_UNLOCKS):
        for level, keys in profile.items():
            merged[level] = merged.get(level, frozenset()) | keys
    return merged
