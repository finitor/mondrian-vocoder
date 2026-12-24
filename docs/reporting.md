# Putting your station on the map

[hamdv.rfcake.com](https://hamdv.rfcake.com) is a live map of who is on Mondrian and Escher,
as they key and unkey, and who hears them. Any program that sends or receives Mondrian or
Escher can report there. This page says how. It needs a WebSocket and JSON, nothing else.

The protocol is the one the [FreeDV Reporter](https://qso.freedv.org) uses, so a program
that already reports FreeDV there can report here with another address.

## Rules

- **Off until the operator turns it on.** Turning on the FreeDV Reporter is not consent for
  this map. Say that the map is public and shows callsign, locator, frequency and what is heard.
- **Only Mondrian and Escher here; never send Mondrian or Escher to the FreeDV Reporter.**
  FreeDV modes such as RADE keep going to qso.freedv.org as before; the map shows those itself.
- **Report only while a radio is connected** and Mondrian or Escher is switched on.
- Callsigns are taken on trust. Send your own, and only callsigns your receiver decoded.

## Mode names

| Mode | Send for |
|---|---|
| `MONDRIAN1` | Mondrian, signal Mondrian 1: the full weights and Mondrian Lite alike |
| `ESCHER1` | Escher, signal Escher 1: the full weights and Escher Lite alike |

The number is the signal number from the project's README, not a version of the program or
the weights. Stations with the same mode name understand each other. Any other mode name takes
your station off the map.

## Connecting

    wss://hamdv.rfcake.com/socket.io/?EIO=4&transport=websocket

Socket.IO version 4 over a plain WebSocket. Every message is text: a type number, then JSON.

| Direction | Text | Meaning |
|---|---|---|
| server → you | `0{"sid":...,"pingInterval":25000,...}` | connected |
| you → server | `40{...sign-on...}` | sign on, see below |
| server → you | `40{"sid":...}` then `42["connection_successful"]` | signed on: start reporting |
| server → you | `44{"message":...}` | refused; the server closes the connection |
| server → you | `2` | ping, every 25 s: answer `3` at once |
| you → server | `42["name",{...}]` | a report, see below |

Leaving is closing the connection. The station disappears from the map.
If the server hears nothing from you for 50 s it closes the connection, so answer the pings.

### Sign-on

```json
40{"role":"report_wo","callsign":"W1AW","grid_square":"FN31","version":"MyApp 1.0","rx_only":false,"os":"linux","protocol_version":2}
```

A callsign (letters and at least one digit, `/` allowed) and a 4 or 6 character locator are
required; without them the server refuses. `version` is shown on the map: name your program.

### Reports

| Name | Fields | When |
|---|---|---|
| `freq_change` | `freq` in Hz, `sideband` `"USB"`, `"LSB"` or `""` | after signing on, and when the dial comes to rest |
| `tx_report` | `mode`, `transmitting` true or false | on keying and unkeying. **Your station appears on the map with the first one** |
| `rx_report` | `callsign` (or `""`), `mode`, `snr` in dB | while receiving, about once a second; counts only after a `tx_report` |
| `message_update` | `message`, up to 100 characters | when the operator changes it |

```
42["freq_change",{"freq":14236000,"sideband":"USB"}]
42["tx_report",{"mode":"MONDRIAN1","transmitting":false}]
42["rx_report",{"callsign":"","mode":"MONDRIAN1","snr":6.5}]
42["rx_report",{"callsign":"K1ABC","mode":"MONDRIAN1","snr":7.0}]
```

Send `rx_report` only while your receiver is locked, and not while you transmit or for 2 s
after. With no callsign yet, send `""`: the map then matches the signal to a station by frequency.

**SNR.** In 3 kHz, as Mondrian's `mondrian_rx_status` gives it. Escher reports signal over noise
density in dB-Hz; subtract 34.8 to get dB in 3 kHz.

**Callsign heard.** The status a receiver gives keeps the last callsign it decoded, also when the
next signal starts. Report a callsign only when it has changed since this signal was found;
until then send `""`. Otherwise the first seconds of an over are put on the previous station.

## Limits

- 5 messages a second on average, 40 at once; above that the connection is closed.
- 4 connections from one address.
- Messages up to 8 KB.

## Trying it

Do not test against the live map: everybody sees your test station. Use a callsign of your
own, and keep the reporting switched off until your program works.
