# Security, Debug Interfaces, and Firmware Update

> Load for secret storage, debug/production interfaces, firmware update integrity, bootloader/secure boot, or untrusted-input hardening.

## Evidence required

Available security features (readout protection, secure storage, OTP, TrustZone/TEE, debug lock, signature verification hardware) are chip-specific. The threat model, update policy, and rollback rules come from the project. Do not invent a security feature the target does not have, and do not claim a protection is enabled without evidence. State which feature is assumed and where it must be confirmed.

This reference is about correctness of security-relevant code paths, not a penetration test. Advanced topics such as side-channel or fault-injection resistance require dedicated analysis and are out of scope for a generic driver review.

## Secrets and sensitive data

- Do not hardcode keys, credentials, or tokens in firmware source or in a readable flash region. Use the target's secure storage / OTP / secure element where available.
- Do not log secrets, key material, or full credentials, even at debug level.
- Zeroize sensitive buffers after use when the platform supports it and the data must not persist; be aware the compiler may optimize away a naive memset, so use the platform's guaranteed-zeroize primitive where one exists.
- Enable readout/debug protection appropriate to the product stage, and document that it is a one-way or restricted operation on many parts.

## Debug and production interfaces

- Identify every debug/backdoor path: JTAG/SWD, UART console, shell commands, test ioctls, undocumented registers.
- In production builds, disable or lock debug interfaces and remove test-only commands according to the product policy; do not leave an always-on shell that can reconfigure hardware or read memory.
- Gate any retained diagnostic interface behind authentication/authorization appropriate to the threat model, and validate its inputs like any other external boundary.
- Do not assume a debug feature is harmless because it is "only for development"; track how it is disabled for release.

## Firmware update integrity and fail-safety

- Verify authenticity and integrity (signature and/or hash as the project requires) **before** applying or booting an image. Reject an invalid image without bricking the device.
- Design for power loss mid-update: use a scheme that always retains a bootable image (for example A/B slots or a recovery path), and define the commit/rollback point explicitly.
- Enforce anti-rollback only when the project requires it, and document the version/counter mechanism; an incorrect anti-rollback rule can permanently lock out valid updates.
- Validate the image header, length, and target region before writing; never trust an externally supplied length or address (see `memory-and-dma.md` bounds rules).
- After writing, verify the stored image (read-back hash/signature) before marking it bootable.
- The bootloader must validate the application image and hand off only to a verified image; define the recovery behavior when validation fails.

## Untrusted-input hardening (security view)

- Treat every external input (bus frames, user ioctl payloads, update images, network packets) as untrusted: validate length, range, and structure before use.
- Prevent integer overflow in size/offset calculations before allocation or copy.
- Do not use externally supplied data as a format string or assume NUL termination.
- Fail closed on validation errors: return a defined error and leave hardware/state safe, rather than proceeding with partial data.

### Review questions

1. Are any secrets hardcoded, logged, or left in readable memory?
2. Which debug/test interfaces exist, and how are they disabled or locked for production?
3. Is an update image verified before apply/boot, and is power-loss mid-update survivable?
4. Are anti-rollback and commit/rollback points defined and correct?
5. Are all external inputs validated for length/range/overflow before use?
6. Does the bootloader validate the image and define a recovery path?

## Authoritative references

- Target security reference manual / datasheet: readout protection, secure storage, debug lock, cryptographic hardware.
- Project threat model and firmware-update policy.
- Linux kernel firmware/secure-boot and module-signature documentation where applicable: <https://docs.kernel.org/>
- MCU vendor security application notes for the specific part (TrustZone, secure boot, OTP).
