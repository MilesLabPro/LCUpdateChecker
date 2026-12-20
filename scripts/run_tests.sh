#!/bin/bash
# Offline macOS tests; generated executables stay outside the checkout.
set -euo pipefail
cd "$(dirname "$0")/.."
test_dir="$(mktemp -d "${TMPDIR:-/tmp}/lcuc-tests.XXXXXX")"
trap 'rm -rf "$test_dir"' EXIT
for suite in core resource animation svg delete library; do
  xcrun --sdk macosx clang -fobjc-arc \
    -framework Foundation -framework CoreGraphics -framework ImageIO -framework CoreServices \
    -lcompression -I. "tests/test_theme_${suite}.m" -o "$test_dir/test_theme_${suite}"
  "$test_dir/test_theme_${suite}"
done

xcrun --sdk macosx clang -fobjc-arc -framework Foundation -I. tests/test_process_policy.m -o "$test_dir/test_process_policy"
"$test_dir/test_process_policy"
xcrun --sdk macosx clang -fobjc-arc -framework Foundation -I. tests/test_background_policy.m -o "$test_dir/test_background_policy"
"$test_dir/test_background_policy"
xcrun --sdk macosx clang -fobjc-arc -framework Foundation -I. tests/test_search_policy.m -o "$test_dir/test_search_policy"
"$test_dir/test_search_policy"
xcrun --sdk macosx clang -fobjc-arc -framework Foundation -I. tests/test_version_map.m -o "$test_dir/test_version_map"
"$test_dir/test_version_map"
xcrun --sdk macosx clang -fobjc-arc -framework Foundation -I. tests/test_guest_check.m -o "$test_dir/test_guest_check"
"$test_dir/test_guest_check"
xcrun --sdk macosx clang -fobjc-arc -framework Foundation -I. tests/test_guest_pet.m -o "$test_dir/test_guest_pet"
xcrun --sdk macosx clang -fobjc-arc -framework Foundation -I. tests/test_audit_policy.m -o "$test_dir/test_audit_policy"
"$test_dir/test_audit_policy"
xcrun --sdk macosx clang -fobjc-arc -framework Foundation -I. tests/test_self_update_verify.m -o "$test_dir/test_self_update_verify"
"$test_dir/test_self_update_verify"
"$test_dir/test_guest_pet"
