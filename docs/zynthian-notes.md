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
- **Another run cut short:** Windows changes its IPv6 address now and then, which drops SSH. `deploy.sh` uses IPv4.
- `./package.sh native 2>&1 | tail` hides a failed build. Check the exit code.

## Measured on that Zynthian

One core, 128 frames: the grand at Full quality 33 to 42 % on average, slowest block 62 %. With 20 notes held: Clavinet 18 %, CP-80 18 %, Rhodes 4 %, Wurlitzer 6 %, Conn 18 %. In a live test of 12 notes a second with the pedal down: no dropouts in 20 seconds.

## If the SD card freezes

`dmesg | grep "stuck being busy"` shows it. Writes hang while Zynthian keeps playing. After a reset, files written shortly before can be full of zeros: Zynthian then logs `Plugin not found: urn:open-grand-lv2:piano` and starts on the empty menu. Unpack `build/package-native/open-grand-lv2-arm64.tar.gz` again, or run `./deploy.sh`, and replace the card. Keep test files in `/dev/shm`, not on the card.
