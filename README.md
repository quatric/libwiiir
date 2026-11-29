# libwiiir

Send infrared remote codes (TV, AV receiver, set-top box...) from the Wii's
sensor bar, built on libogc2.

Based on [WiiIR](https://github.com/dakotath/WiiIR), SingIR and OptimizeIR by Dakota Thorpe, used with
permission. See `NOTICE`.

The sensor bar transmitter follows OptimizeIR's IR blaster and SingIR, also by Dakota Thorpe: the frame
worked out first into marks of whole carrier cycles and the spaces after them, then every edge sent on an
absolute timebase deadline with interrupts off. Built with devkitPro's devkitPPC and
[libogc2](https://github.com/extremscorner/libogc2) (Extrems).

- Loads [Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB) `.ir` files
  as they are: parsed codes and raw captures
- Every protocol Flipper-IRDB uses: NEC, NECext, NEC42, NEC42ext, Samsung32,
  RC5, RC5X, RC6, SIRC (12/15/20), Kaseikyo, RCA, Pioneer, plus JVC and raw
  timings. All 301,915 signals in Flipper-IRDB load and encode
  (except 20 broken raw captures that have no marks).
- Pronto hex (learned `0000` codes)
- The carrier is timed on the CPU timebase with interrupts off, and the sensor
  bar is switched back on afterwards, so Wii Remote pointing keeps working

For the Wii U itself (not vWii) there is
[libwiiuir](https://github.com/quatric/libwiiuir), the same calls sending
from the GamePad.

## Build

Requires devkitPro with devkitPPC and libogc2.

```sh
export DEVKITPRO=/opt/devkitpro DEVKITPPC=/opt/devkitpro/devkitPPC
make            # produces lib/libwiiir.a
make install    # copies into $DEVKITPRO/portlibs/ppc
make test       # host test of the encoders and .ir reader, no devkitPro needed
```

As a submodule:

```sh
git submodule add https://github.com/quatric/libwiiir.git libwiiir
```

then build it from your Makefile (`$(MAKE) -C libwiiir`) and add
`-Ilibwiiir/include` to your includes, `-Llibwiiir/lib -lwiiir` ahead of `-lz -logc`.

## Use

```c
#include <ir_wii.h>

ir_remote tv;
if (IR_LoadRemote("sd:/ir/Samsung_TV.ir", &tv) == 0) {
    IR_Send(IR_FindSignal(&tv, "Power"));   /* names as in the file */
    IR_FreeRemote(&tv);
}

IR_SendCode(IR_PROTO_NEC, 0x04, 0x08);      /* or a code directly */
```

`IR_Send*` blocks until the code has been sent (about 70-140 ms) and returns 0,
or a negative value. `IR_Encode()` gives the mark/space timings without sending.

### With libwiiinput

[libwiiinput](https://github.com/quatric/libwiiinput) turns every controller
into `WPAD_BUTTON_*` bits, so a mapping is a table of button to signal name:

```c
static const struct { u32 button; const char *signal; } map[] = {
    {WPAD_BUTTON_1, "Power"}, {WPAD_BUTTON_PLUS, "Vol_up"},
    {WPAD_BUTTON_MINUS, "Vol_dn"}, {WPAD_BUTTON_UP, "Ch_next"},
};

INPUT_Update();
u32 down = INPUT_ButtonsDown();
for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
    if (down & map[i].button)
        IR_Send(IR_FindSignal(&tv, map[i].signal));
```

## The device database (irdb.dat)

The [Logitech Harmony IR archive](https://github.com/pickysysadmin/logitech-harmony-ir-archive) (CC0) in one file: 259,388 devices from 7,179 makers in 30
categories, about 5.4 MB.

```sh
make irdb HARMONY=path/to/logitech-harmony-ir-archive    # writes irdb.dat (python3)
```

Harmony's device types become plain categories (TV, Amplifier, Satellite / TV
box...). Devices that have the same codes (four in five) share one copy of
them, and every distinct code (151,378 of about 2.1 million buttons) is
stored once in a code table. The code sets, which only name each button's
code, are packed into zlib blocks of about 32 KB, the code table into blocks
of 256 codes, and the index (categories, makers, models) is one more zlib
stream. Opening the file reads the index; loading a remote inflates its set's
block and the few code blocks it uses. Each code is its Pronto burst pairs
(the first frame and two repeats; Sony codes three times).
`tools/irdb_harmony.py` gives the layout. Version 2 files (no code table)
still load. Reading it needs zlib
(`-lz`).

The older version 1 file, from [Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB)
(`make irdb-flipper IRDB=path/to/Flipper-IRDB`), still loads: an index
followed by every device as zlib-compressed Flipper `.ir` text, as `ir_wii.h`
describes.

Remotes can also be added by hand in an XML file in WiiIR's schema, loaded next
to `irdb.dat`:

```xml
<Manufacturers>
  <Manufacturer name="Samsung"><DeviceList>
    <DeviceEntry name="UE40" category="TVs">
      <ButtonEntry name="Power"><Data>NECext:0x7F00,0xEA15</Data></ButtonEntry>
      <ButtonEntry name="Vol_up"><Data frequency="38000" duty="0.33">9000 4500 560 ...</Data></ButtonEntry>
      <ButtonEntry name="Mute"><Data>RAW:0000 006C 0022 0002 ...</Data></ButtonEntry>
    </DeviceEntry>
  </DeviceList></Manufacturer>
</Manufacturers>
```

`<Data>` is `Protocol:address,command` (Flipper's values, decimal or `0x`
hex), raw timings in microseconds with a `frequency` (and `duty`), or
`RAW:` with Pronto hex.

```c
ir_db db = {0};
IR_DbAdd(&db, "sd:/apps/MyApp/irdb.dat");
IR_DbAdd(&db, "sd:/apps/MyApp/irdb_custom.xml");  /* your own, kept across updates */

int tv = IR_DbFind(&db, "TVs", "Samsung", "Samsung_BN59-01175N");
ir_remote r;
if (tv >= 0 && IR_DbLoad(&db, tv, &r) == 0) { ... IR_FreeRemote(&r); }
IR_DbFree(&db);
```

`IR_DbAdd` only indexes a file (`db.devices[]`: manufacturer, category, name,
button count). `IR_DbLoad` reads one device when it is needed, so the
database never has to fit in memory.

## Notes

- The sensor bar must be plugged in; the code goes out of its LEDs.
- Interrupts are off while a frame is sent (up to ~140 ms for Sony codes,
  which repeat three times). Audio may skip during that time.
- Not thread-safe across RC5/RC6 toggle bits; send from one thread.
- `source/ir_encode.c`, `source/ir_file.c`, `source/ir_db.c`, `tools/irdb_dat.c` and `tests/ir_test.c` are the same
  files as in libwiiuir; change them in both.

## License

Apache License 2.0, see `LICENSE` and `NOTICE`.


---

## Contact

- Email: quatricsoftware@gmail.com
- Discord: https://discord.gg/GDsUqK498S
