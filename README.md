# libwiiir

Send infrared remote codes (TV, AV receiver, set-top box...) from the Wii's
sensor bar, built on libogc.

Based on [WiiIR](https://github.com/dakotath/WiiIR) by Dakota Thorpe, used with
permission. See `NOTICE`.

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

Requires devkitPro with devkitPPC and libogc.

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
`-Ilibwiiir/include` to your includes, `-Llibwiiir/lib -lwiiir` ahead of `-logc`.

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

## Notes

- The sensor bar must be plugged in; the code goes out of its LEDs.
- Interrupts are off while a frame is sent (up to ~140 ms for Sony codes,
  which repeat three times). Audio may skip during that time.
- Not thread-safe across RC5/RC6 toggle bits; send from one thread.
- `source/ir_encode.c`, `source/ir_file.c` and `tests/ir_test.c` are the same
  files as in libwiiuir; change them in both.

## License

Apache License 2.0, see `LICENSE` and `NOTICE`.
