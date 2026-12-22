---
description: Start here to learn how driver-tmp117 works, from the chip to your code, one step at a time.
---

# Learn the TMP117 driver

Start here: what the TMP117 does, how the driver is built, one call followed step by step, and the pages to read next.

## The chip in one paragraph

<!-- generated: chip-summary -->
The **TMP117** is a digital temperature sensor with a 16-bit result in steps of 1/128 °C, accurate to 0.1 °C from -20 °C
to 50 °C, a programmable alert window and a small EEPROM, read over I2C or SMBus (1 Features, [p.
1](https://www.ti.com/lit/gpn/TMP117#page=1)).
<!-- /generated -->

<!-- figure: chip-hero -->
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="diagrams/chip-hero.dark.svg">
  <img src="diagrams/chip-hero.svg"
    alt="Overview of the TMP117, a digital temperature sensor with a 16-bit result in steps of 1/128 °C,
    accurate to 0.1 °C from -20 °C to 50 °C, a programmable alert window and a small EEPROM, read over
    I2C or SMBus. A MCU talks to it over I2C; it drives ALERT line; it reads back Die temperature.
    Headline figures: ±0.1 °C maximum error, -20 to 50 °C; 1/128 °C per count, 16-bit result; 1.8 to 5.5
    V supply, 1.7 V up to 70 °C; 3.5 µA typical at one result per second; 400 kHz fastest SCL; 0.15 µA
    typical in shutdown.">
</picture>
<!-- /figure -->

[More about the chip](index.md){ .md-button }

## How the driver is built

The driver is three layers, and only one of them is yours. The driver core knows the TMP117: its registers, its timing
and its checks. The port contract names the few functions it needs from your board, and your port class supplies them
with your MCU's SDK. The core never calls an SDK itself, so the same code runs on any MCU and on your computer, where
the tests run against a model of the TMP117.

<!-- figure: driver-layers -->
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="diagrams/driver-layers.dark.svg">
  <img src="diagrams/driver-layers.svg"
    alt="Layer diagram: your application calls the TMP117 core, which sends register reads and writes through
    the I2C port contract to the port class you write, which drives the chip; the core and the contract
    are the same on every MCU.">
</picture>
<!-- /figure -->

[Read the architecture](architecture.md){ .md-button }

## Follow one call

Sequence of one temperature read: your code calls the TMP117 core, which reads Temp_Result through your port, refuses
the 8000h value, converts counts and returns a Result. Open **Step through this figure** under the drawing to follow it
one message at a time; the participant each step involves lights up.

<!-- figure: read-call -->
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="diagrams/read-call.dark.svg">
  <img src="diagrams/read-call.svg"
    alt="Sequence of one temperature read: your code calls the TMP117 core, which reads Temp_Result through
    your port, refuses the 8000h value, converts counts and returns a Result.">
</picture>
<!-- /figure -->

## A reading path

Read these in order the first time; each one builds on the one before.

<div class="kb-steps" markdown>

1. **Run it.** [Quickstart](quickstart.md) builds the host example on your computer and shows what a working start looks
   like, before you wire anything.
2. **Wire the chip.** [Hardware](hardware.md) has the pins, the reference circuit and the parts, each tied to the
   datasheet.
3. **See the bytes.** [On the bus](bus.md) shows the frames the driver sends and the timing the chip needs.
4. **Understand the layers.** [Architecture](architecture.md) maps each layer to its files and explains the design
   choices.
5. **Know your part.** [Contract](contract.md) lists exactly what your port must do, and what the driver promises in
   return.
6. **Write your port.** [Porting](porting.md) walks through a port for your MCU and how to check it.
7. **Use the API.** [API guide](api-guide.md) shows the calls for each task, with code that compiles.
8. **Fix what goes wrong.** [Troubleshooting](troubleshooting.md) goes from symptom to cause, cheapest check first.

</div>

## How far it has been checked

<span class="kb-badge kb-badge--amber">H0</span>

Level H0: tested against a model of the TMP117 written from its datasheet, not yet checked on a real chip. The [hardware
validation levels](https://kokeb-labs.github.io/principles/#hardware-validation-levels) explain what moves a driver to
the next level.

## Words this site uses

Type a word to filter the list. The [Kokeb Labs glossary](https://kokeb-labs.github.io/learn/glossary/) has the rest.

<div class="kb-filter" data-label="Filter the words" data-placeholder="a word, such as port" markdown>

Config
:   The settings the driver applies to the chip when it starts.

Host model
:   Code that behaves like the TMP117, written from the datasheet, so the tests run on a computer with no hardware.

I2C
:   A two-wire bus shared by several chips, each with its own address. The MCU starts every transfer.

Port
:   Your class that moves bytes for the driver on your MCU. It is the only part of a driver-tmp117 build that calls your
    SDK.

Port contract
:   The functions your port must have. The compiler checks them, so a missing or wrong one is a build error, not a fault
    on the bench.

Register
:   A numbered location inside the chip that holds a setting or a result. The driver reads and writes them for you.

Release candidate
:   A version tagged before its release. It becomes the release once it has been checked on real hardware.

Result
:   What every driver call returns: the value, or an error code that says what went wrong. The driver never throws.

</div>

## Where it fits

driver-tmp117 is one of the Kokeb Labs chip drivers. [How the system fits
together](https://kokeb-labs.github.io/learn/system/) shows where drivers sit between your firmware, kb-core and the MCU
ports.
