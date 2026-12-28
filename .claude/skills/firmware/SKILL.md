---
name: firmware
description: Build a firmware in the cloud, deliver it through S3 and hand it over to the Mac session that flashes it. Use to compile, deliver or flash a firmware.
---

The cloud session writes code, builds and runs host tests. The Mac session only flashes and
reads the serial log. It never builds or changes code.

## Build

- Read `specs/development.md` first.
- If `/opt/esp/env.sh` does not exist, stop and tell the maintainer: the session is
  probably in the wrong environment.
- Activate ESP-IDF in every command: `. /opt/esp/env.sh && idf.py ...`. The message
  "fatal: not a git repository" is normal.
- Use one folder and one `sdkconfig` per chip, and keep the `-D` options in every build.
  `<chip>` is `esp32` (M5Paper) or `esp32s3` (Metro):

```bash
idf.py -B build-<chip> -D SDKCONFIG=build-<chip>/sdkconfig -D IDF_TARGET=<chip> build
```

- Put lasting settings in `sdkconfig.defaults` (all chips) or `sdkconfig.defaults.<chip>`,
  never only in `build-<chip>/sdkconfig`, which is lost with the folder.

## Choose what to deliver

| Case | Kind | File | Address |
|---|---|---|---|
| Update | `app` | `build-<chip>/<project>.bin` | `app.offset` in `build-<chip>/flasher_args.json` |
| First installation, or partition table, bootloader or flash settings changed | `full` | `build-<chip>/firmware.bin` | `0x0` |

An update keeps the settings stored in flash. The full file erases them: warn the
maintainer first. Create it with:

```bash
idf.py -B build-<chip> merge-bin -o firmware.bin
```

## Deliver

The proxy signs the upload. The AWS variables hold dummy values. Never show the bucket name.

```bash
file="<file from the table>"
name="<project>-<chip>-<kind>-$(date -u +%Y%m%dT%H%M%SZ).bin"
curl -fsS --aws-sigv4 "aws:amz:$FIRMWARE_S3_REGION:s3" \
  --user "$AWS_ACCESS_KEY_ID:$AWS_SECRET_ACCESS_KEY" -T "$file" \
  "https://$FIRMWARE_S3_BUCKET.s3.$FIRMWARE_S3_REGION.amazonaws.com/<project>/$name"
sha256sum "$file"
```

Give the name, size and SHA-256 in the conversation.

## Hand over to the Mac session

The Mac session sees neither this conversation nor this repository. Send it the complete
text below, with every `<...>` replaced except `<port>`.

````text
Flash a firmware on the board connected to this Mac.

Rules:
- Work only in the approved folder. If you need a path or a tool outside it, stop and ask.
- Do not build, change code or commit.
- Never print the keys or the bucket name.
- Stop at the first error and report it word for word.

1. Download (keys and bucket name are in the Keychain):

name="<name>"
bucket="$(security find-generic-password -a firmware -s firmware-s3-bucket -w)"
printf 'user = "%s:%s"\n' \
  "$(security find-generic-password -a firmware -s firmware-s3-id -w)" \
  "$(security find-generic-password -a firmware -s firmware-s3-secret -w)" |
curl -fsS -K - --aws-sigv4 "aws:amz:eu-north-1:s3" -o "$name" \
  "https://$bucket.s3.eu-north-1.amazonaws.com/<project>/$name"
shasum -a 256 "$name"

2. Continue only if the SHA-256 is <sha256>.

3. Find the port with: ls /dev/cu.*
   Then flash:

esptool --chip <chip> -p <port> write-flash <address> "$name"

4. Read the serial log at 115200 baud for 20 seconds after a reset.

5. Report: the SHA-256, the result of the flash, and the serial log lines that show a
   normal start or an error.
````

Then copy the result and the useful log lines into this conversation. Never send the
maintainer to read the output of the Mac session. Do not ask the maintainer to check that
the firmware starts: the serial log shows it.
