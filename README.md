# CrossPoint #5032: page-load memory regression

This is an isolated ESP32-C3 component test, not a full reader, real SD card or physical device test. **Do not flash the test guest.** It deliberately runs the allocator low. The EPUB is synthetic. Opening it alone on a healthy reader is not expected to fail.

## Replay

From the unpacked folder, with a local upstream clone containing both commits, PlatformIO and esp-emu 0.49.0 (Linux):

```sh
repo=/path/to/crosspoint-reader
git -C "$repo" fetch --no-recurse-submodules origin develop pull/5032/head
mkdir base pr
git -C "$repo" archive 82ff6e63c72ea30de4016605bc05a916d4a2e213 | tar -xf - -C base
git -C "$repo" archive 18284072e79c381295a4a0082b198cd3eaf2fc20 | tar -xf - -C pr
for version in base pr; do
  (
    cd "$version-c3" || exit 1
    pio run -e c3 || exit 1
    esp-emu --chip esp32c3 --firmware .pio/build/c3/firmware.factory.bin \
      --elf .pio/build/c3/firmware.elf --net user --timeout 95s --log-color never --exit-on QA5032_DONE
  )
done
```

The cache input is in memory. The actual Page and TextBlock sources are included from each archive; rendering, storage and image decoding are stubs. The guest uses the ESP-IDF allocator, no PSRAM, Arduino-ESP32 3.3.11, C++20 with -fno-exceptions. The simulator supplied the first page of each chapter, using its own page table to slice the 0.bin section. notes.epub is the input behind notes.bin (20 elements, 8 footnotes, 8 links). The guest never needs network access.

## What to check

Both versions should load the normal pages. Look for "same=1" (round-trip bytes), "intact=1" (allocator integrity) and the fragmented text case where the largest block is too small for 2048 bytes. The last case deliberately leaves separated small blocks plus one contiguous area. It calls Page::deserialize on notes.bin. Specific heap sizes vary with toolchain and layout.

* Base: 47,116 B free, largest 5,108 B. Page loads, same=1 and QA5032_DONE.
* PR: 47,208 B free, largest 5,108 B. Aborts in vector<PageLink>::_M_default_append from Page::deserialize. Two runs each. See evidence/{base,pr}*.log.
* Additional diagnostic, not part of the unmodified runs: in the same PR guest switch only the read capacity between 0 and 2048 and print heap/max before resize. Both start with 47,360 B free and max 5,108 B. The links need 8 x 264 = 2,112 contiguous bytes. Max before resize was 2,676 B (pass twice) vs 1,012 B (abort). See evidence/diagnostic.log. The nonzero capacity is still alive at resize. No change to write buffering.
* Supplemental text sweep in evidence/text-*.log used a descending contiguous reservation instead of the final fragmented notes case. Both builds can fail under extreme pressure; the regression is failing while the base still succeeds.

This does not measure frequency on hardware or real SD latency.
