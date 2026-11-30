# Flashing the DC-1 LineageOS GSI

Two safe phases. Start with DSU (no unlock, no root, reversible) to sanity
check the image; only then unlock and flash for permanence.

> **Back up first.** A GSI flash replaces the system partition. The stock
> image can be restored via Daylight's tooling / an OTA zip — have one at
> hand before unlocking. See daylighthacker.wiki for stock assets.

## Phase 0 — verify the image with DSU (recommended first step)

DSU lets you *test-boot* a GSI from Android without unlocking the bootloader
or touching partitions. The community's preferred tool for the DC-1 is
[DSU Sideloader](https://github.com/VegaBobo/DSU-Sideloader) (the
daylighthacker.wiki GSI list points to it as the standard path).

1. Enable Developer options (tap Build number 7×), enable **USB debugging**.
2. Install DSU Sideloader, grant it the DSU writer permission.
3. Point it at the built `system.img`, confirm the DSU slot, reboot.
4. You boot into the GSI. Test: display, touch, wifi, the **Amber QS tile**
   (`AmberControl`), grayscale, refresh presets.
5. Reboot to stock (DSU automatically discards or you delete the DSU slot).

Bugs found at this stage are free — iterate on the delta (docs/amber.md) and
rebuild without touching your stock setup.

### DSU without the Sideloader app

`gsi_tool` is on the device already and works straight from `adb shell` —
**no root, no DSU Sideloader, no Shizuku**. If you'd rather not install an
app to test-boot an image:

```bash
gzip -k system.img                          # a raw .img will NOT work — see below
adb push system.img.gz /storage/emulated/0/Download/

# hand the image to DSU directly. KEY_SYSTEM_SIZE is the UNCOMPRESSED size.
adb shell am start-activity \
  -n com.android.dynsystem/.VerificationActivity \
  -a android.os.image.action.START_INSTALL \
  -d file:///storage/emulated/0/Download/system.img.gz \
  --el KEY_SYSTEM_SIZE $(stat -c%s system.img) \
  --el KEY_USERDATA_SIZE 8589934592

# have the tablet in hand: this puts a confirmation dialog on screen.
# when the notification says the install finished:
adb shell gsi_tool enable && adb reboot

# back to stock:
adb shell gsi_tool disable && adb reboot     # `gsi_tool wipe` drops the slot
```

Four things that cost time here:

- **DSU dispatches on the file extension, not the contents.**
  `InstallationAsyncTask.verifyAndPrepare()` accepts only `.gz` or `.zip`; a
  raw `.img` throws `UnsupportedFormatException` no matter how valid it is.
  Gzip it — and keep the declared system size the **uncompressed** byte count
  (`KEY_SYSTEM_SIZE`), which is what `stat -c%s system.img` above gives you.
- **The DSU gets its own empty userdata** (8 GB as sized above; the stock
  ~100 GB partition is invisible from inside it). Fine for hardware
  validation, not representative for storage testing.
- **ADB access drops out twice** — after the unlock wipe, and again on the
  first DSU boot. USB debugging has to be re-enabled from Developer options
  each time; the DSU has its own fresh settings.
- **`gsi_tool enable` persists across reboots.** DSU is reversible, but it is
  not one-shot: every reboot lands back in the GSI until you run `gsi_tool
  disable`. Worth knowing before you conclude a multi-day test (battery,
  deep sleep) was measuring stock.

## Phase 1 — permanent install (unlock + flash)

A custom GSI requires an **unlocked bootloader** (this unit ships locked:
`ro.boot.vbmeta.device_state=locked`, verified boot `green`). Unlocking wipes
data, is usually one-way-per-firmware, and (on some MediaTek configs) needs
the vendor's flashing tool. This is the only step that can't be done from
this repo's docs generically; current unlock/flash specifics live with the
DC-1 community (daylighthacker.wiki) — the flow below is the standard one.

```bash
# 0) On the device: Developer options → OEM unlocking.

# 1) Boot into the bootloader, unlock
adb reboot bootloader
fastboot flashing unlock            # confirm on screen; wipes data

# 2) Boot fastbootd (userspace fastboot for dynamic partitions)
fastboot reboot fastboot
# 3) Disable dm-verity/vbmeta verification so the unsigned GSI boots
fastboot --disable-verity --disable-verification flash vbmeta vbmeta.img
# 4) Flash the GSI to system (A/B handled automatically)
fastboot flash system system.img
fastboot reboot
```

Expected result: LineageOS 23.2 boots, unrooted, amber on by default at full
(`screen_brightness_amber_rate=1023`), Play Services absent until Phase 2.

If the unit refuses to boot a GSI even with vbmeta disabled, the
`ro.boot.product.hardware.sku`/`ro.boot.*` gates may need a specific vbmeta /
davinci keyword; capture `fastboot getvar all` and check the wiki/community
before flashing further.

## Phase 2 — Google Play Services (MindTheGapps)

The fork ships **without** GMS by design. Flash MindTheGapps separately —
it is the source-available set recommended by LineageOS:

1. Download the MindTheGapps zip matching the Android version
   (`MindTheGapps-16.x-arm64` from the LineageOS wiki / their GitHub
   releases).
2. Flash from a recovery that supports adb sideload
   (`adb reboot recovery` → `Apply update from ADB` →
   `adb sideload MindTheGapps-…-arm64.zip`), or
   boot the GSI once, then use a holders/repack flow (see below).

If no working recovery exists for the DC-1 yet, use the repack path included
in `tools/build-release.sh` (`--with-gapps=path/to/MindTheGapps.zip`): it
un-sparses `system.img`, merges the GApps APKs/libs into the image, and
re-sparses — one artifact, flashed with the same `fastboot flash system`.

> Play Services caveat: Play Protect shows *uncertified* on this device (any
> non-Google build), and since the 2026 enforcement that blocks Play Store
> app installs/updates until the device is registered. Fix + full write-up:
> [`docs/play-certification.md`](play-certification.md). Play-Integrity-only
> apps (banking/Wallet) may still refuse; see docs/rom-choice.md.

## Get back to stock

Full procedure: [`docs/restore-stock.md`](restore-stock.md) — MediaTek SP Flash
Tool, **Download Only** mode, stock `0.9.9.58`, then Daylight's OTA path
(`1.0.18` → Android 16). Short form: reboot to fastbootd and restore the stock
`system`/`vbmeta` images you backed up in the beginning; that only reverts the
system slot, so use the SP Flash Tool flow if you want a genuine stock unit
back (correct preloader/boot/`vbmeta`, no disabled verity).

## Troubleshooting

**"android.process.media has stopped working" loop after flashing over kept
`/data`** — a previous OS build left a newer `downloads.db` schema behind
(e.g. v116) and the GSI's DownloadProvider (v114) refuses SQLite downgrades,
so the shared media process crash-loops. One-time fix, no wipe needed:

```
adb shell pm clear com.android.providers.downloads
```

Download history from the old OS is discarded; the provider recreates a
compatible database immediately.
