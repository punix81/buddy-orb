#pragma once
#include <stdint.h>

// Exclusivement depuis setup/loop. La tache ne voit que des files completes.
struct NetworkService {
  bool running = false;
  bool failed = false;
  uint32_t last = 0;

  template<class Handle, class Create, class Launch, class Release>
  void start(uint32_t now, Handle& snapshot, Handle (&charts)[2],
             Create create, Launch launch, Release release) {
    if (running || (failed && now - last < 30000)) return;
    last = now;
    snapshot = create(false);
    if (snapshot) charts[0] = create(true);
    if (charts[0]) charts[1] = create(true);
    running = charts[1] && launch();
    failed = !running;
    if (running) return;
    for (auto& queue : charts) {
      if (queue) release(queue);
      queue = nullptr;
    }
    if (snapshot) release(snapshot);
    snapshot = nullptr;
  }
};
