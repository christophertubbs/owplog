# Standard stream capture

[StreamState](capture.h) tracks one stream at a time. The sequence below uses stdout. For stderr, use `stderr` and `fileno(stderr)`. The implementation lives in [capture.cpp](../../../src/system_io/capture.cpp).

## Why not `tee` from `<fcntl.h>` or `boost::iostreams::tee`?

These two `tee` implementations are definitly helpful and attractive, but both come with their own obstacles

### Why not `tee` from `<fcntl.h>`?

The `tee` function isn't used because it will require just about the same amount of work and includes additional 
constraints, such as *only* working with pipes. You would still need to:

- Create and manage `pipe`
- Redirect and restore descriptors using `dup` and `dup2`
- Handle partial transfers and interrupts
- Coordinate blocking behavior and backpressure
- Read the secondary pipe to construct messages
- Ensure that the additional usage of `splice` (which the currently implementation doesn't use) consumes the
_exact_ number of bytes before calling `tee` again.

This forces even more complexity.

### Why not `boost::iostreams::tee`?

While `boost::iostreams::tee` offers great abstractions, it won't intercept `printf` from Fortran or direct writes. 
There would _still_ need to be a good amount of wrapping logic, some of which may be even more complicated due to 
the additional use of `boost`. You'd then need to use `boost` _and_ the current capture mechanism.

## Setup

1. Get the stream descriptor with `fileno(stdout)`, normally fd 1. This descriptor number is recorded in `state.stream_descriptor`.
2. Call `fflush(stdout)` to send any buffered output to the original destination before redirecting the stream.
3. Call `dup(stream_descriptor)`. The returned descriptor is recorded in `state.original_destination_descriptor` and keeps the original destination open for teeing and restoration.
4. Call `pipe(pipe_descriptors)`. The read end, `pipe_descriptors[0]`, is recorded in `state.capture_descriptor`. The write end is `pipe_descriptors[1]`.
5. Call `dup2(pipe_descriptors[1], stream_descriptor)`. Stdout keeps its descriptor number, which now refers to the pipe's write end.
6. Call `close(pipe_descriptors[1])` to release the extra descriptor for the write end. Writes to stdout still enter the pipe through `state.stream_descriptor`.

## Capture

The reader thread calls `read(state.capture_descriptor, ...)` to consume bytes from the pipe. It tees them to the original destination with `write(state.original_destination_descriptor, ...)` and turns captured text into log records.

## Teardown

1. Call `fflush(stdout)` while stdout still points to the pipe. This sends remaining bytes from the stdio buffer into capture.
2. Call `dup2(state.original_destination_descriptor, state.stream_descriptor)`. On success, this restores stdout's original destination and releases its reference to the pipe's write end.
3. Once all references to the write end are closed, the reader drains the remaining bytes, reaches EOF, and calls `close(state.capture_descriptor)`. Join the reader before releasing the saved destination.
4. Call `close(state.original_destination_descriptor)` after the reader and any other borrowers have finished using it. Reset the saved member to `-1`. Stdout remains open on `state.stream_descriptor`.

## Those aren't _directly_ used

Additional wrapper functions and abstractions have been added to make operations clearer and offer more helpful results.
`int dup2(int __fd, int __fd2)` and its documentation aren't particularly descriptive. However, 
`OperationResult redirect_file_descriptor(const int source_descriptor, const int descriptor_to_redirect)` **_is_**, 
even by just a little. With `dup2`, you even need to know what to do with that `int` status code. With an 
`OperationResult`, you now have further context into what exactly failed.

File descriptors may as well be file system pointers, so these are abstracted out to keep the cognitive overhead low. 
The ability to create a Windows implementation to bridge the gap between file system interfaces is just a nice bonus.