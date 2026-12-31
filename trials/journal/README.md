# Journal on a microSD card and in flash: trial firmware

Temporary firmware for [issue 17](https://github.com/psol/chaudavant/issues/17). It runs the `journal` component on
the hardware, on the Metro or on the M5Paper, without the plug or the network. It checks what the host
tests cannot see:

- Is the journal written on a real card, and is the oldest day deleted when the card is full?
- Do the lines kept in flash survive a crash and a restart?
- Are the last days kept in flash when a month is written?
- On the M5Paper, do the card and the screen work in turn on their shared bus?
- How long does each line take, with and without a card?

The card must be in FAT32. The trial writes in its `journal` folder, and leaves the file of 13 January 2027.
It deletes the oldest day of that folder: do not use a card that already holds a real journal.

## Sequence

1. At the first start, the firmware writes lines, deletes a fake old day, writes a
   simulated month in flash, then crashes on purpose.
   On the M5Paper, it also draws eight black bars, one between each pair of lines: they must be complete and equal.
2. After the crash, it notes the restart, then prints the file and the incidents kept in flash. It ends with `--- Fin`.
3. Remove the card and restart: the trial must also reach `--- Fin`, with the incidents. The lines about files say
   `ÉCHEC`, as expected.

Each check prints `OK` or `ÉCHEC` on the serial port.

## Build

```sh
idf.py -B build-esp32s3 -D SDKCONFIG=build-esp32s3/sdkconfig -D IDF_TARGET=esp32s3 build   # Metro
idf.py -B build-esp32 -D SDKCONFIG=build-esp32/sdkconfig -D IDF_TARGET=esp32 build         # M5Paper
```

The journal needs its own partition. Flash the bootloader, the partition table and the application separately, at the
addresses in `flasher_args.json`: unlike the full file, this keeps the settings stored in flash, such as a Bluetooth
pairing.
