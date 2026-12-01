/*
 * File: good_raii.cpp
 * Purpose: demonstrate a correct C++ RAII wrapper: single ownership, deleted
 * copy, reset-on-move, release in the destructor, and fallible construction.
 * Contract: target_open/target_close stand in for the platform handle API.
 * Do not let an exception cross an ISR or a C callback boundary; in no-exception
 * builds use an init()/factory returning a status instead of throwing.
 */

#include <stdexcept>
#include <utility>

extern int target_open(const char *path); /* Returns fd >= 0, or negative error. */
extern void target_close(int fd);

/*
 * Good device wrapper.
 * Exactly one object owns the descriptor at a time; moving transfers ownership
 * and resets the source; the destructor releases exactly once.
 */
class Device {
public:
    /* Factory makes failure explicit instead of leaving a half-valid object. */
    static Device open(const char *path)
    {
        int fd = target_open(path);
        if (fd < 0)
            throw std::runtime_error("device open failed");
        return Device(fd);
    }

    ~Device()
    {
        if (fd_ >= 0)
            target_close(fd_);
    }

    Device(const Device &) = delete;
    Device &operator=(const Device &) = delete;

    Device(Device &&other) noexcept : fd_(other.fd_) { other.fd_ = -1; }

    Device &operator=(Device &&other) noexcept
    {
        if (this != &other) {
            if (fd_ >= 0)
                target_close(fd_);
            fd_ = other.fd_;
            other.fd_ = -1;
        }
        return *this;
    }

    int fd() const { return fd_; }

private:
    explicit Device(int fd) : fd_(fd) {}
    int fd_;
};

/*
 * Demonstrates single ownership: the descriptor moves, it is never copied.
 */
void good_raii_usage(const char *path)
{
    Device original = Device::open(path);
    Device moved = std::move(original); /* original.fd_ is now -1. */
    (void)moved.fd();
}
