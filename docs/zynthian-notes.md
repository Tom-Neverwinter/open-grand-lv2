# Putting Open Grand on a Zynthian

Notes from a real install on 27 December 2026: Zynthian V5, Raspberry Pi 5 (8 GB), ZynthianOS `oram-2601.1` on Debian 12, 48 kHz, 128 frames.

## Upload a new version

```bash
./deploy.sh
```

Run it from this folder, in Git Bash on Windows. It copies the source, builds it on the Zynthian, runs every test there (about 200 seconds) and installs the result. Then restart Zynthian from its Admin menu, after saving your snapshot.

- It finds the Zynthian at `zynthian.local`. For another address: `./deploy.sh root@192.168.x.x`.
- It logs in with the key `~/.ssh/zynthian_open_grand`. After reinstalling ZynthianOS the key is gone. Open **Terminal** in webconf and paste:
  `mkdir -p /root/.ssh && echo "PUBLIC KEY" >> /root/.ssh/authorized_keys`, with the contents of `~/.ssh/zynthian_open_grand.pub` as PUBLIC KEY.
- After a reinstall, SSH also warns that the host has changed. Clear the old entry with `ssh-keygen -R zynthian.local`.

## Show the piano on the display

```bash
ssh -i ~/.ssh/zynthian_open_grand root@zynthian.local "/root/open-grand-lv2/install.sh screen on"
```

Then restart Zynthian and open the piano's controls: strings, keys and pedals follow what you play. `screen off` brings the normal pages back. On `oram` this adds one line to `zynthian_engine_jalv.py`, because that version has a fixed list of plugin screens. A Zynthian update removes the line, so switch it on again afterwards.

With the Conn selected, the screen is its console: stop tabs, percussion, rhythm, modifiers and registrations. It sends MIDI controllers through Zynthian's own UI path, so it works in any chain. The tabs start on Theatre each time Zynthian starts, and do not follow stops switched from a MIDI keyboard. A chain plays on one MIDI channel, so only the solo manual sounds. Test it without a Zynthian: `python test/widget.py src/zynthian_widget_open_grand.py`.

To photograph the display: `DISPLAY=:0 import -window root /tmp/screen.png`.

## Check that it plays

With Open Grand as the first chain, on MIDI channel 1:

```bash
ssh -i ~/.ssh/zynthian_open_grand root@zynthian.local /zynthian/venv/bin/python3 /root/open-grand-lv2/tools/zynthian_live_test.py
```

It takes 25 seconds and is silent. Expect a pitch near 440 Hz and 0 dropouts.

## Where things are on the Zynthian

| What | Where |
| --- | --- |
| Source and build | `/root/open-grand-lv2` |
| Installed plugin | `/zynthian/zynthian-plugins/lv2/open-grand.lv2` |
| Plugin list | `/zynthian/config/engine_config.json` |
| Preset list, made by the installer | `/zynthian/config/jalv/presets_Open_Grand.json` |
| Snapshots | `/zynthian/zynthian-my-data/snapshots/000/`, ours is `015-Open Grand.zss` |
| What opens at startup | `last_state.zss` in the `snapshots` folder |
| Previous plugin version | `/root/open-grand-backup` |
| Settings from before the first install | `/root/backup-before-open-grand` |

## Things that went wrong once

- **Windows line endings** break the scripts on Linux. `deploy.sh` removes them.
- **`<iterator>`** must be included for `std::begin`. GCC 12 needs it, clang on Windows does not.
- **`add_engine`** does not exist in Zynthian 2601. The installer then uses Zynthian's own scan, and keeps all other entries as they were.
- **A bank and a preset with the same name:** Zynthian drops the bank's name from the front of the preset's name, and will not load a preset left without one. That is why the bank is called Grand Piano.
- **MIDI controls:** Zynthian passes only the pedals (CC 64, 66, 67, 69) to a plugin. The Conn's tabs, the Wurlitzer's vibrato (CC1) and the Clavinet's switches (CC16, 17) do nothing until their numbers are in the chain's `cc_route`. The snapshot `015-Open Grand` has them all. A chain you add yourself does not.
- **Panels of the CP-80, Rhodes and PSRs:** the plugin takes them as CC 40 to 46 and 52 to 61, but the Zynthian screen does not show them. Do not route these on a chain played from the Oxygen Pro Mini: its knob 4 (CC 40), sliders (CC 44 to 47) and mode buttons (CC 54 to 56) send the same numbers and would move them too.
- **Piano data:** the plugin uses `src/lune.bin`, repaired by `tools/repair.py`, not the one in `vendor/`. After changing it, run `tools/even_pianos.py` twice in the family edition, building before each run, and copy `src/evening_builds.h` here.
- **Another run cut short:** Windows changes its IPv6 address now and then, which drops SSH. `deploy.sh` uses IPv4.
- `./package.sh native 2>&1 | tail` hides a failed build. Check the exit code.

## Measured on that Zynthian

One core, 128 frames: the grand at Full quality 33 to 42 % on average, slowest block 62 %. With 20 notes held: Clavinet 18 %, CP-80 18 %, Rhodes 4 %, Wurlitzer 6 %, Conn 18 %. In a live test of 12 notes a second with the pedal down: no dropouts in 20 seconds.

## If the SD card freezes

`dmesg | grep "stuck being busy"` shows it. Writes hang while Zynthian keeps playing. After a reset, files written shortly before can be full of zeros: Zynthian then logs `Plugin not found: urn:open-grand-lv2:piano` and starts on the empty menu. Unpack `build/package-native/open-grand-lv2-arm64.tar.gz` again, or run `./deploy.sh`, and replace the card. Keep test files in `/dev/shm`, not on the card.

## Hardware controls

- `src/zynthian_ctrldev_oxygen_pro_mini.py` is a Zynthian control device driver. `install.sh` links it into `zyngine/ctrldev`. A Zynthian update or reinstall can remove the link: run the installer again.
- What the Oxygen Pro Mini sends is written at the top of that file. In DAW mode the sliders and knobs arrive twice, on ports 1 and 3. The port 3 copy clashes with the stop tabs of the Conn, so the driver keeps that port away from all synths.
- To see what a control sends: `jack_midi_dump name`, then `jack_connect system:midi_capture_1 name:input`. `aseqdump` cannot open the ports while Zynthian runs.
- `python test/oxygen.py` checks the driver without a Zynthian.
- A small yellow `1#1` under a control means Zynthian has learned a MIDI controller for it (channel#number), which can happen by accident in its learn mode. Mod then turned the Instrument control. The driver now keeps CC 1 from being learned.

## Zynthian Vangelis (checked on 2612.2, 27 December 2026)

- **Fresh card:** the first start takes minutes and restarts by itself. If it is cut short, Zynthian believes it is set up and stays black: `/etc/systemd/system/zynthian.service` still holds `#ZYNTHIAN_UI_DIR#`. Write the card again.
- **After a fresh card** the login key is gone and the machine has a new identity: `ssh-keygen -R zynthian.local`, then add the key again.
- **Screen:** found by itself through `zyngui/widgets_user/zynthian_widget_open_grand.py`. `screen on` is only for 2601 and older.
- **Controller:** 2612.2 reads `zyngine/ctrldev_user/`. Later code reads `/zynthian/zynthian-my-data/ctrldev`. The installer fills both.
- **Updates** run `git clean -f`, which deletes loose files and links in Zynthian's folders but not whole folders. So `ctrldev_user` must be a real folder, not a link.
- **Older snapshots** load: version 3 is converted.
- **Names of signals** moved from the managers to `zynsigman`. The driver handles both.
- The driver is also in the `oxygen-pro-mini` branch of github.com/Tom-Neverwinter/zynthian-ui. Change it here first, then copy it there.

## Pad lights of the Oxygen Pro Mini

- They can be set in DAW mode only, on port 3. Tried on the real keyboard (firmware 2.15), 27 December 2026.
- Take them over: `F0 00 01 05 7F 00 00 6B 00 01 01 F7`, then `F0 00 01 05 7F 00 00 6C 00 01 03 F7`. Give them back: the second one with `00` in place of `03`.
- Then a note on channel 1 per pad (not channel 10, on which the pads play), with the colour as velocity: two bits each for red, green and blue, plus 64 to blink. Red 3, green 12, blue 48, white 63.
- The lights are 40-43 for the top row and 48-51 for the bottom row, although the bottom pads play 36-39. Both rows and blinking were confirmed by eye. The lights of the second pad bank are not known yet.
- These numbers come from how Ableton Live drives the same keyboard. Its switch to an Ableton mode (`6D 00 01 02`) is not needed.
- A general driver for any instrument is in `F:\midi\zynthian-ui`, branch `ctrldev-oxygen-pro-mini`, pushed to the fork; what is left is in its issue list.
