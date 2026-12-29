# LatinIME native engine (vendored)

`src/` is `native/jni/src` from AOSP's LatinIME keyboard, taken from
LineageOS's copy:

- Repository: https://github.com/LineageOS/android_packages_inputmethods_LatinIME
- Branch: `lineage-24.0`
- Commit: `a765bfeddb42edd7ded7240e79aa2939f1aef240` (15 Dec 2026)
- Licence: Apache-2.0 (see `NOTICE`)

Changes made here are kept small and in separate commits whose subject
starts with `latinime:`, so they can be re-applied when updating. List:

- `latinime: Add plain-array ProximityInfo and result access`: a
  ProximityInfo constructor and `SuggestionResults::takeSuggestions()` that
  don't need JNI.

To update: copy a newer `native/jni/src` over `src/`, then re-apply the
`latinime:` commits (`git log --oneline -- engine/latinime/src`).
