#include <errno.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

/* SP Flash Tool v6.2228 calls TIOCCBRK while opening the DC-1 serial port.
 * A port without break support already has nothing to clear.
 * Forward the raw third argument using the vendor binary's Linux x86-64 ABI.
 */
#if !defined(__linux__) || !defined(__x86_64__)
#error "Build this adapter for the x86-64 Linux version of SP Flash Tool"
#endif
int flash_ioctl(int fd, unsigned long request, unsigned long argument) __asm__("ioctl");
int flash_ioctl(int fd, unsigned long request, unsigned long argument)
{
    int result = syscall(SYS_ioctl, fd, request, argument);
    if (result == -1 && errno == EOPNOTSUPP && request == TIOCCBRK) {
        static const char message[] = "DC-1: serial port does not implement break; continuing after clear-break.\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        return 0;
    }
    return result;
}
