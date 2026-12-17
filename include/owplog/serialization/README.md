# Log record serialization

A codec represents a whole `LogRecord` as data that a caller can store or
transfer. This directory provides a byte-buffer interface and one concrete
implementation, `JSONCodec`. The codec works on one record at a time. The
caller chooses the destination and supplies the boundaries between records.

```mermaid
flowchart LR
    Record["LogRecord"] --> Codec["JSONCodec"]
    Codec --> Text["record_to_string returns a JSON object"]
    Text --> Bytes["encode copies bytes to a Buffer"]
    Bytes --> Caller["Caller stores and frames each record"]
    Caller --> View["BufferView over one JSON object"]
    View --> Decode["decode parses and reads record fields"]
```

## What each header defines

| Header | What it defines |
| --- | --- |
| [codec.h](codec.h) | The abstract `Codec` interface, an owning `Buffer` alias for `std::vector<std::byte>`, and a non-owning `BufferView` alias for `std::span<const std::byte>`. |
| [json_codec.h](json_codec.h) | The Boost.JSON-backed `JSONCodec` implementation. It inherits `Codec` privately, so clients use the concrete type directly. |

## How to use it

- Instantiate `owplog::serialization::JSONCodec`. Use
  `record_to_string(record)` for JSON text or `encode(record)` for an owning
  byte buffer. The overload `encode(record, buffer)` appends bytes to the
  supplied buffer and returns the number appended. Retain the length of each
  encoded record when you append multiple records.
- Pass a `BufferView` over a single JSON object to `decode()` and keep the
  backing storage alive for the call. There are overloads that return a
  record or fill an existing one. Parsing and field conversion can throw.
- The JSON representation includes `level` and `origin` as strings,
  `timestamp_unix_ms` as wall-clock milliseconds from the Unix epoch, and
  `monotonic_time` as milliseconds from the steady clock's own epoch. The
  latter has no wall-clock meaning across independent processes or machines.
  Other fields include logger name, message, thread ID, process ID, language,
  rank, and the nested `source` object.

The current encoder and decoder disagree on the source field layout. The encoder
places `file`, `line`, and `function` under `source`. The decoder reads those
three keys at the top level, so decoding an object produced by the encoder
throws at source extraction. Treat decoding as subject to that limitation when
choosing how to store and consume records. See the
[implementation](../../../src/serialization/json_codec.cpp).
