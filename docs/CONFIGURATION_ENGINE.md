# Configure OWPLog with JSON

<!-- Generated documentation: requires further review. -->

[TOC]

A configuration file describes which messages you want to keep, what each line
should look like, and where the lines should go. The same file can describe
output for an application that logs from C++, C, Fortran, or Python. The native
C++ host loads the file, usually at startup.

> **Before you run.** Check the JSON for errors and missing names. The examples
> include sample output so you can see what each format does.

## Build your first configuration

1. **Name a format.** In `formatters`, give a `PatternFormatter` a name such as
   `brief`. Write the text you want in `format`. OWPLog fills in fields such as
   `%(levelname)s` and `%(message)s` from each record.
2. **Choose a destination.** In `handlers`, define a `ConsoleHandler` called
   `screen`. Set its `formatter` to `brief` so it uses the format from step 1.
3. **Connect the destination.** Put `screen` in the root logger's `handlers`
   list. The root logger is the general route. Use `loggers` to describe a
   route for a component with its own logger name.
4. **Pick a minimum level.** Use `INFO` for routine progress, `DEBUG` for
   details, or `WARNING` for a quieter log. A minimum of `WARNING` describes
   a route for warnings and more serious messages.
5. **Save and check the file.** Save it as `owplog.json` or another name chosen
   by your host. Use double quotes for keys and strings. Leave out comments and
   trailing commas. Check the file with the parser before applying it.

```json
{
  "version": 1,
  "formatters": {
    "brief": {
      "class": "PatternFormatter",
      "format": "%(levelname)s %(name)s: %(message)s"
    }
  },
  "handlers": {
    "screen": {
      "class": "ConsoleHandler",
      "formatter": "brief"
    }
  },
  "root": {
    "level": "INFO",
    "handlers": ["screen"]
  }
}
```

**Sample line**

```text
INFO forecast: Loaded 18 basins
```

Names you choose, such as `screen` and `brief`, are case-sensitive. Copy them
exactly when you refer to them. The `class` value names the OWPLog type that
does the work. Use the built-in spelling, such as `ConsoleHandler`.

## JSON syntax and top-level options

Wrap the file in braces. Use square brackets for lists and lowercase `true`
and `false` for on and off settings.

| Field | Type | Default when omitted | Interpretation |
| --- | --- | --- | --- |
| `version` | Integer | `1` | Only `1` is accepted. Include it explicitly. |
| `formatters` | Object of named objects | Empty | Formatter definitions. |
| `filters` | Object of named objects | Empty | Filter definitions. |
| `handlers` | Object of named objects | Empty | Output definitions. |
| `loggers` | Object of named objects | Empty | Named logger definitions. |
| `root` | Object | Logger defaults | Root logger definition. |
| `disable_existing_loggers` | Not validated | None | Discarded, not applied. |
| `incremental` | Not validated | None | Discarded, not applied. |

Optional fields/sections generally treat `null` as omitted. Supply a class for every formatter, handler, and filter so the host can build
it. Give each filter a string `name` as well.

Unknown keys are generally preserved in an internal `extra` map. Preservation
does not imply support by the runtime. The C++ `force` member is not populated
by JSON `force`; that JSON key is only an extra. There is no JSON include
mechanism, environment-variable expansion, `${cwd}` substitution, or
`${application_name}` substitution.

## Formatters

Each entry in `formatters` is an object:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `class` | String | None | Formatter type. The default class is `PatternFormatter`. |
| `format` | String | `[%(asctime)s] %(levelname)s %(filename)s#%(lineno)d - %(message)s` | Exact record-text template. |
| `datefmt` | String | <code>\%Y-\%m-\%dT\%H:\%M:\%S\%z</code> | Local-time template for `%(asctime)s`. |
| `validate` | Boolean | `true` | Parsed, but not used to validate pattern strings. |
| `defaults` | Any non-null JSON value | Absent | Retained, but not substituted by `PatternFormatter`. |
| `style` | Not validated | None | Discarded; does not enable Python `{}` or `$` formatting. |
| `()` | Not validated | None | Discarded; does not invoke a factory or replace `class`. |

Other options are preserved as extras. Direct C++ `PatternFormatter` construction
has different default pattern/date strings from the configuration defaults
above. Specify both strings when consistent output matters.

### Exact record placeholders

`format` performs exact string replacement. It is not a general Python `%`,
`printf`, or `std::format` expression. Only these spellings are replaced:

| Placeholder | Value |
| --- | --- |
| `%(asctime)s` | Record creation time rendered with `datefmt`, in local time. |
| `%(levelname)s` | Uppercase level name. |
| `%(levelno)d` | Numeric level. |
| `%(name)s` | Record's logger/component name. |
| `%(message)s` | Producer's message text. |
| `%(filename)s` | Filename portion of the supplied source path. |
| `%(pathname)s` | Supplied source path, unchanged; not necessarily absolute. |
| `%(lineno)d` | Source line; normally `0` when unavailable. |
| `%(funcName)s` | Supplied source function/procedure name. |
| `%(thread)d` | Producer thread identifier rendered through a C++ stream; not necessarily an OS/Python thread ID. |
| `%(process)d` | Process ID. |
| `%(rank)d` | Parallel worker number supplied by the caller. The default depends on the entry point. |
| `%(language)s` | Language label supplied by the caller or set by the entry point. |
| `%(origin)s` | `Application`, `CapturedStdout`, `CapturedStderr`, or `CAbi`. |
| `%(relativeCreated)d` | Milliseconds from the native utility initialization timestamp, using the monotonic clock. |
| `%(elapsed)s` | Absolute elapsed duration from that timestamp as `HH:MM:SS.mmm`; hours can exceed two digits. |

Unknown placeholders remain literal. `%(lineno)s`, `%(levelname)-8s`,
`%(relativeCreated)f`, `%(msecs)d`, and `%(threadName)s` are unsupported.
There is no special `%%` escape in the record template; ordinary percent
characters remain unchanged. Legacy short tokens such as <code>\%T</code>, <code>\%L</code>, and <code>\%m</code>
are not record placeholders in the current formatter.

Replacement proceeds sequentially across fields. A placeholder inside message
text or metadata can consequently be replaced by a later pass. Do not rely on
producer text containing placeholder spellings remaining literal.

The formatter adds no final newline; console/file handlers add one. Embedded
newlines remain multiline, and fields are not sanitized or escaped.

### Dates and times

`datefmt` is passed to `std::put_time` after conversion with `localtime_r`.
This is a separate formatting language from record placeholders:

| Date token | Meaning |
| --- | --- |
| <code>\%Y</code> | Four-digit year. |
| <code>\%m</code> | Month, `01`–`12`. |
| <code>\%d</code> | Day of month, `01`–`31`. |
| <code>\%H</code> | Hour, `00`–`23`. |
| <code>\%M</code> | Minute, `00`–`59`. |
| <code>\%S</code> | Seconds. |
| <code>\%z</code> | Numeric UTC offset where supported by the platform. |
| <code>\%Z</code> | Timezone name where supported by the platform. |
| `%%` | Literal percent sign in the date string. |

<code>\%Y-\%m-\%dT\%H:\%M:\%S\%z</code> produces a value shaped like
`2026-11-16T14:05:09+0000`. The process environment determines the timezone;
there is no JSON UTC/timezone setting. Fractional wall-clock seconds are not
appended automatically, and Python's <code>\%f</code> microsecond convention is not
implemented. `%(elapsed)s` is elapsed duration, not a fractional timestamp.

### Useful text templates

Compact console output:

```text
%(levelname)s %(name)s: %(message)s
```

Source diagnostics:

```text
[%(asctime)s] %(levelname)s %(pathname)s:%(lineno)d %(funcName)s - %(message)s
```

Parallel and cross-language diagnostics:

```text
[%(asctime)s +%(elapsed)s] pid=%(process)d rank=%(rank)d lang=%(language)s origin=%(origin)s %(name)s: %(message)s
```

Put the desired text in the formatter's JSON `format` string. A JSON newline
escape (`\n`) adds a real line break to the log.

## Levels

A logger checks its level first, then each attached handler checks its own
level. For example, a logger at `DEBUG` can feed a console at `INFO` and a file
at `DEBUG`. The console shows fewer lines while the file keeps the details.
Logger and handler levels accept an integer or a name such as `"INFO"`. Names
are case-insensitive and may have spaces around them.

| Name | Aliases | Number |
| --- | --- | --- |
| `TRACE` | `NOTSET` | `0` |
| `DEBUG` | — | `10` |
| `INFO` | — | `20` |
| `WARNING` | `WARN` | `30` |
| `ERROR` | — | `40` |
| `CRITICAL` | `FATAL` | `50` |
| `OFF` | — | `60` |

Use these exact numbers. Other integers round up to the next listed threshold:
`11` becomes `INFO`, values at/below zero become `TRACE`, and values above 50
become `OFF`. A string such as `"20"` is not a recognized name. `NOTSET` maps
to the lowest native threshold, not Python's inherited-level behavior.

## Handlers

| Field | Type | Parser default | Meaning |
| --- | --- | --- | --- |
| `class` | String | None | Handler type. The default class is `ConsoleHandler`. |
| `level` | String or integer | `INFO` | Minimum level this handler accepts. |
| `formatter` | String | Absent | Reference to a formatter entry. Parsing an omitted field clears the C++ struct's initial `default` reference. |
| `filters` | Array of strings | Empty | Filter references. |
| `()` | Not validated | None | Discarded; no factory invocation. |

Class-specific options belong **directly in the handler object**. The parser
collects them into the C++ `extra` map. A JSON `extra` object instead creates
an extra named `extra`, rather than providing the expected constructor options.

The automatically registered `ConsoleHandler` reads these constructor options:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `stderr_for_errors` | Boolean | `true` | Send `ERROR` and higher to stderr, other levels to stdout. |
| `suppress_captured_streams` | Boolean | `true` | Skip captured stdout/stderr records whose original output is already teed to the console. |

Use `FileHandler` to write to a file. The following JSON is the value of one
named entry in `handlers`.

```json
{
  "class": "FileHandler",
  "level": "DEBUG",
  "formatter": "detail",
  "path": "./logs/model.log",
  "append": true
}
```

Set `path` to a file in an existing directory. A relative path starts from
the host process’s working directory. Include the directory in the path, as in
`./model.log`. Set `append` to `true` to keep earlier lines or `false` to clear
the file when it opens. The default is `true`.

JSON `enabled` and `maximum_buffer_size` are only extras; they do not set the
corresponding typed handler members. Those retain C++ defaults of `true` and
1 MiB. Class-specific option types are checked by constructors, not the parser;
`"true"` is not a boolean `true`.

## Filters

Give each filter a string `class` and `name`. The object key is its
reference in handler/logger arrays; `name` is its internal configuration name.
Keeping them identical makes configurations easier to follow.

`LevelFilter` keeps records at or above its minimum level. Set `level` to
a string such as `"WARNING"`. This filter requires a level name in quotes.

`SubstringFilter` checks for an exact piece of text in the message. Set
`substring` to a nonempty string such as `"station 0410"`. Set `include` to
`true` to keep messages that contain that text, or `false` to drop them.
Matching is case-sensitive. The default for `include` is `true`.

Filter-specific options are top-level properties of each filter object, as with
handlers. `()` factories are discarded here too.

## Root and named loggers

The `root` object and each `loggers` entry accept:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `level` | String or integer | `INFO` | Minimum level this logger accepts. |
| `handlers` | Array of strings | Empty | Handler references. |
| `filters` | Array of strings | Empty | Filter references. |
| `propagate` | Boolean | `true` | Stored; hierarchical dispatch is not implemented. |
| `disabled` | Boolean | `false` | When `true`, the logger drops its records. |

Logger names are object keys, such as `solver.routing`. Dots are part of the
name. If a record uses a name with no matching entry, the bus copies the root
logger settings for that name. To give a component its own route, add its exact
name to `loggers` and list each destination in `handlers`. An empty or omitted
handler list leaves that logger with no destinations.

Logger `formatter` and `name` keys are extras, not typed options. Place a
formatter reference on the handler. The configuration uses the object keys to look up named entries.

## Loading and diagnostics

In the C++ host, include `owplog/owplog.h` and call
`owplog::configureFromJSON(std::filesystem::path{"owplog.json"})` at startup,
before sending records. You can also pass a `std::string`. The function prints
parser warnings to stderr and throws `std::invalid_argument` on parser errors.
Applying the settings has its own checks, such as opening a log file. Once the
bus is configured, later calls do not replace its settings. Restart the host
to load an edited JSON file.

To inspect input without starting the logger, use
`owplog::configuration::parse_logging_dict_config_json_file(path, result)` or
`parse_logging_dict_config_json(stream, result)`. Both return a
`LoggingDictConfiguration`. Inspect `JsonParserResult::warnings` and `errors`;
`result.ok()` only means its errors vector is empty. Diagnostics append to the
supplied result, so use a fresh result for independent validation.

Parser errors include unreadable files, invalid JSON, wrong recognized-field
types, a missing filter `name`, unknown logger or handler level names, and versions
other than 1.
Missing named formatter/filter/handler references produce **warnings**, not
errors, with paths such as `$.handlers.console.formatter`. Resolve them before
applying a standalone configuration; runtime construction requires the targets.

The parser also accepts missing or unknown class names. Check class names and
class-specific settings against the tables above. Unsupported placeholders
stay visible in the output. There is no automatic CLI option
or environment variable that loads JSON; the host must choose a path and call
the native API.

Python's `logging.config.dictConfig` is separate. It can configure the package's
`owplog.OwplogHandler`, but not these native output settings. The C, Fortran, and
Python C-ABI clients submit messages; the native host owns configuration.

## Example configurations

Each file is complete JSON. Sample lines show how the patterns render records
with the matching names, levels, and metadata.

### Watch a river forecast for trouble

Keep the terminal focused on warnings and errors during a forecast. An
operator can see which component reported the problem and when it happened.
The root logger accepts routine messages. The console filter keeps warnings
and errors, sending warnings to stdout and errors to stderr.

```json
{
  "version": 1,
  "formatters": {
    "watch": {
      "class": "PatternFormatter",
      "format": "%(asctime)s %(levelname)s %(name)s | %(message)s",
      "datefmt": "%H:%M:%S"
    }
  },
  "filters": {
    "operator_alerts": {
      "class": "LevelFilter",
      "name": "operator_alerts",
      "level": "WARNING"
    }
  },
  "handlers": {
    "terminal": {
      "class": "ConsoleHandler",
      "formatter": "watch",
      "filters": ["operator_alerts"],
      "stderr_for_errors": true
    }
  },
  "root": {
    "level": "INFO",
    "handlers": ["terminal"]
  }
}
```

```text
06:42:19 WARNING river.stage | Cedar Creek is approaching flood stage
06:43:02 ERROR gauge.reader | No water-level reading from station 0410
```

### Trace a message across languages and ranks

Include the parallel worker number, process ID, and language when tracking a
slow step in a mixed-language model. Use the elapsed field to see how much time
has passed on the process that produced the message. Compare elapsed times
within a process, since each process has its own starting point.

```json
{
  "version": 1,
  "formatters": {
    "parallel": {
      "class": "PatternFormatter",
      "format": "+%(elapsed)s %(levelname)s rank=%(rank)d pid=%(process)d %(language)s %(name)s | %(message)s"
    }
  },
  "handlers": {
    "diagnostics": {
      "class": "ConsoleHandler",
      "level": "DEBUG",
      "formatter": "parallel"
    }
  },
  "root": {
    "level": "DEBUG",
    "handlers": ["diagnostics"]
  }
}
```

```text
+00:00:03.084 DEBUG rank=7 pid=24017 Fortran solver | Finished tile 42
+00:00:03.211 DEBUG rank=7 pid=24017 Python writer | Queued runoff for tile 42
```

### Keep a separate log for input retries

Send routine status to the screen and give the `input.reader` logger its own
file with source locations. Create `./logs` in the working directory before
applying this configuration. The
desired file route appends records so earlier runs stay available for review.

```json
{
  "version": 1,
  "formatters": {
    "status": {
      "class": "PatternFormatter",
      "format": "%(levelname)s %(name)s | %(message)s"
    },
    "source": {
      "class": "PatternFormatter",
      "format": "%(asctime)s %(levelname)s %(filename)s:%(lineno)d %(funcName)s | %(message)s"
    }
  },
  "handlers": {
    "screen": {
      "class": "ConsoleHandler",
      "formatter": "status"
    },
    "reader_file": {
      "class": "FileHandler",
      "level": "DEBUG",
      "formatter": "source",
      "path": "./logs/input-reader.log",
      "append": true
    }
  },
  "root": {
    "level": "INFO",
    "handlers": ["screen"]
  },
  "loggers": {
    "input.reader": {
      "level": "DEBUG",
      "handlers": ["reader_file"],
      "propagate": false
    }
  }
}
```

**Sample terminal line**

```text
INFO forecast | Starting the morning run
```

**Sample file line**

```text
2026-11-27T06:40:05+0000 DEBUG reader.cpp:118 open_grid | Retrying rainfall grid after a short read
```
