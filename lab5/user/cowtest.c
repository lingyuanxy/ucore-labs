#include <error.h>
#include <stdio.h>
#include <ulib.h>

#define PAGE_SIZE 4096

static volatile unsigned char private_data[2 * PAGE_SIZE] __attribute__((aligned(PAGE_SIZE)));
static volatile unsigned char wait_area[2 * PAGE_SIZE] __attribute__((aligned(PAGE_SIZE)));
static const unsigned int read_only __attribute__((used)) = 0x1234;

static void check_user_stores(void)
{
    private_data[0] = 11;
    private_data[PAGE_SIZE] = 22;
    int pid = fork();
    assert(pid >= 0);
    if (pid == 0)
    {
        assert(private_data[0] == 11 && private_data[PAGE_SIZE] == 22);
        private_data[0] = 33;
        int grandchild = fork();
        assert(grandchild >= 0);
        if (grandchild == 0)
        {
            assert(private_data[0] == 33 && private_data[PAGE_SIZE] == 22);
            private_data[0] = 55;
            exit(17);
        }
        int code = 0;
        assert(waitpid(grandchild, &code) == 0 && code == 17);
        assert(private_data[0] == 33 && private_data[PAGE_SIZE] == 22);
        exit(23);
    }

    private_data[PAGE_SIZE] = 44;
    int code = 0;
    assert(waitpid(pid, &code) == 0 && code == 23);
    assert(private_data[0] == 11 && private_data[PAGE_SIZE] == 44);
    // After the other references disappear, the last owner can write in place.
    private_data[0] = 66;
    assert(private_data[0] == 66);
    cprintf("COW user stores and nested fork pass.\n");
}

static void check_kernel_writeback(void)
{
    wait_area[PAGE_SIZE - 2] = 0x11;
    int observer = fork();
    assert(observer >= 0);
    if (observer == 0)
    {
        for (;;)
        {
            assert(wait_area[PAGE_SIZE - 2] == 0x11 &&
                   wait_area[PAGE_SIZE - 1] == 0 &&
                   wait_area[PAGE_SIZE] == 0 &&
                   wait_area[PAGE_SIZE + 1] == 0);
            yield();
        }
    }

    int worker = fork();
    assert(worker >= 0);
    if (worker == 0)
    {
        exit(0x12345678);
    }

    assert(waitpid(worker, (int *)(wait_area + PAGE_SIZE - 2)) == 0);
    assert(wait_area[PAGE_SIZE - 2] == 0x78 && wait_area[PAGE_SIZE - 1] == 0x56 &&
           wait_area[PAGE_SIZE] == 0x34 && wait_area[PAGE_SIZE + 1] == 0x12);

    yield();
    assert(kill(observer) == 0);
    int code = 0;
    assert(waitpid(observer, &code) == 0 && code == -E_KILLED);
    cprintf("COW cross-page kernel writeback pass.\n");
}

static void check_readonly_mapping(void)
{
    // A normal store issued by a child must still fault on immutable data.
    int pid = fork();
    assert(pid >= 0);
    if (pid == 0)
    {
        const volatile unsigned int *address = &read_only;
        asm volatile("sw zero, 0(%0)" : : "r"(address) : "memory");
        exit(91);
    }
    int code = 0;
    assert(waitpid(pid, &code) == 0 && code == -E_FAULT);
    const volatile unsigned int *address = &read_only;
    assert(*address == 0x1234);
    cprintf("Read-only mapping isolation pass.\n");
}

int main(void)
{
    check_user_stores();
    check_kernel_writeback();
    check_readonly_mapping();
    cprintf("cowtest pass.\n");
    return 0;
}
