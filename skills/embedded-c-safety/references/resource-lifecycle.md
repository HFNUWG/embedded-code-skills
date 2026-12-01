# Resource Lifecycle

> Companion to `SKILL.md` Pass 1. Load when the code creates handles, opens devices, allocates buffers, or supports reconfiguration.

## The one rule that prevents most leaks

**Every resource acquired must be released on every exit path between acquisition and the end of the function.**

`return`, `goto`, `break`, and error branches are the usual suspects. The fix is either:

1. acquire late, release early (smallest possible window), or
2. single-exit cleanup block.

## Pattern A — acquire late

Bad: allocate for the whole function even though only one branch needs it.

```c
int handle_frame(frame_t *f) {
    uint8_t *scratch = malloc(SCRATCH_SIZE);   /* needed by 1 of 4 branches */
    if (!scratch) return -ENOMEM;
    if (f->kind == KIND_RAW) {
        int rc = process_raw(f, scratch);
        free(scratch);
        return rc;
    }
    free(scratch);
    return process_compressed(f);
}
```

Better: move the allocation into the branch that uses it.

```c
int handle_frame(frame_t *f) {
    if (f->kind == KIND_RAW) {
        uint8_t scratch[SCRATCH_SIZE];         /* or pool_acquire() */
        return process_raw(f, scratch);
    }
    return process_compressed(f);
}
```

## Pattern B — single-exit cleanup

When multiple resources must be held at once, acquire in order and release in reverse order in one place.

```c
int pipeline_start(pipeline_t *p) {
    int rc;
    p->dev = NULL;
    p->buf = NULL;

    rc = dev_open(&p->dev, p->id);
    if (rc < 0) goto out;

    rc = buf_alloc(&p->buf, p->size);
    if (rc < 0) goto out;

    rc = dev_start(p->dev);
    if (rc < 0) goto out;

    return 0;

out:
    if (p->buf) buf_free(p->buf);
    if (p->dev) dev_close(p->dev);
    return rc;
}
```

Rules for the cleanup block:

- Guard every release with a null check, because earlier acquisitions may have failed.
- Release in reverse order.
- Never mix "cleanup after failure" with "normal shutdown" logic unless the same function is idempotent.

## Pattern C — C++ RAII

In C++, express the same rule with destructors instead of `goto`.

```cpp
class Device {
public:
    explicit Device(const char *path) : fd_(::open(path, O_RDWR)) {
        if (fd_ < 0) throw std::system_error(errno, std::generic_category());
    }
    ~Device() { if (fd_ >= 0) ::close(fd_); }

    Device(const Device &) = delete;             // no double close
    Device &operator=(const Device &) = delete;

    int fd() const { return fd_; }

private:
    int fd_;
};
```

Checklist for RAII types:

- destructor releases
- copy deleted, or move implemented with source reset
- construction throws on failure instead of leaving a half-valid object

## Hot reload and reconfiguration

Reconfiguration is where leaks hide, because the old instance is often forgotten.

```c
int model_reload(engine_t *e, const char *path) {
    handle_t *next = NULL;
    int rc = handle_open(&next, path);
    if (rc < 0) return rc;                 /* old handle untouched on failure */

    handle_t *old = e->handle;
    e->handle = next;                      /* single atomic swap point */
    if (old) handle_close(old);            /* release exactly once */
    return 0;
}
```

Rules:

1. Build the replacement **before** destroying the old one, so failure leaves the system running.
2. Swap with one assignment, never with a chain of field updates.
3. If readers access the handle concurrently, protect the swap with a lock or use atomic pointer swap; never let a reader observe a half-updated struct.

## Review questions

1. Is the resource created once, or once per loop iteration?
2. Does every `return` after creation release it?
3. Does any path release it twice?
4. Is release order the reverse of acquisition?
5. On reconfiguration, is the old instance released exactly once?
