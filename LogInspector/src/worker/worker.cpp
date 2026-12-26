#include "worker.h"

namespace inspector {

Worker::Worker(Task task, QObject *parent) : QThread(parent), task_(std::move(task)) {}

Worker::~Worker() {
    cancel();
    wait();
}

void Worker::run() {
    int last = -1;
    result_ = execute(task_, [this, &last](int percent) {
        if (cancellationRequested()) return false;
        if (percent != last) {
            emit progressChanged(percent);
            last = percent;
        }
        return true;
    });
}

} // namespace inspector
