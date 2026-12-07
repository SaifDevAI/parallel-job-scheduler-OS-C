{
  "targets": [
    {
      "target_name": "os_core",
      "sources": [
        "c-core/os_core.c",
        "c-core/bridge.cc",
        "c-core/scheduler.c",
        "c-core/counter.c",
        "c-core/sem_demo.c",
        "c-core/deadlock.c"
      ],
      "include_dirs": [
        "<!@(node -p \"require('node-addon-api').include\")"
      ],
      "defines": [
        "NAPI_CPP_EXCEPTIONS"
      ],
      "cflags": [
        "-Wall",
        "-Wextra",
        "-pthread"
      ],
      "cflags_cc": [
        "-std=c++17",
        "-fexceptions"
      ],
      "libraries": [
        "-pthread"
      ],
      "cflags!": [
        "-fno-exceptions"
      ],
      "cflags_cc!": [
        "-fno-exceptions"
      ]
    }
  ]
}
