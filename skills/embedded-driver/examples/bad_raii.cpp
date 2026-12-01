/*
 * File: bad_raii.cpp
 * Purpose: intentionally defective C++ resource wrapper for the examples.
 * Defects: implicit copy causes double close, no move support, and construction
 * leaves a half-valid object on failure without signaling the caller.
 * This file demonstrates defects; it is not production driver code.
 */

extern int target_open(const char *path); /* Returns fd >= 0, or negative error. */
extern void target_close(int fd);

/*
 * Bad device wrapper.
 * The compiler-generated copy constructor/assignment copy fd_, so two objects
 * close the same descriptor. A failed open is not reported to the caller.
 */
class BadDevice {
public:
    explicit BadDevice(const char *path) : fd_(target_open(path)) {}
    ~BadDevice()
    {
        if (fd_ >= 0)
            target_close(fd_);
    }

    int fd() const { return fd_; }

private:
    int fd_;
};

/*
 * Demonstrates the double-close defect: `copy` and `original` both own fd_.
 */
void bad_raii_usage(const char *path)
{
    BadDevice original(path);
    BadDevice copy = original; /* Implicit copy: two owners of one descriptor. */
    (void)copy.fd();
}
