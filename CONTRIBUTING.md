# Contributing

Keep packet parsing bounded and explicit. Do not decode network bytes by casting them to packed C++ structures. Preserve the one-producer/one-consumer contract of the SPSC ring, and document any change to queue ownership or memory ordering.

New feed fields need a format-version policy. Changes to sequence handling must define what happens to the book after a gap. Any latency result must name the timestamp points and clock domain.

Build before proposing a change:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
```

Keep generated captures and build output out of version control. Benchmark claims must include machine, compiler, build flags, capture, overflow mode, and the exact command.
