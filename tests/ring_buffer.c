#include "test.h"
#include <sys/uio.h>
#include "../src/ring_buffer.h"

#define CAP 8
#define REALCAP 7

struct S {
    ring_buffer_t rb;
    char buf[REALCAP];
};

int main(void)
{
    struct S s;

    rb_init(&s.rb, CAP);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 1);
    assert_eq(int, "%d", rb_is_full(&s.rb), 0);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), 0u);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), REALCAP);

    struct iovec iov[2];

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf);
    assert_eq(size_t, "%zu", iov[0].iov_len, REALCAP);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 0);

    ////////////////////////////////////////////////////////////////////////////

    rb_produce(&s.rb, 1);
    assert_eq(size_t, "%zu", s.rb.rb_head, 0);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 1);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 0);
    assert_eq(int, "%d", rb_is_full(&s.rb), 0);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), 1u);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), REALCAP - 1);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 1);
    assert_eq(size_t, "%zu", iov[0].iov_len, REALCAP - 1);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf);
    assert_eq(size_t, "%zu", iov[0].iov_len, 1);

    ////////////////////////////////////////////////////////////////////////////

    rb_produce(&s.rb, 2);
    assert_eq(size_t, "%zu", s.rb.rb_head, 0);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 3);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 0);
    assert_eq(int, "%d", rb_is_full(&s.rb), 0);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), 3u);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), REALCAP - 3);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 3);
    assert_eq(size_t, "%zu", iov[0].iov_len, REALCAP - 3);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf);
    assert_eq(size_t, "%zu", iov[0].iov_len, 3);

    ////////////////////////////////////////////////////////////////////////////

    rb_produce(&s.rb, 4);
    assert_eq(size_t, "%zu", s.rb.rb_head, 0);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 7);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 0);
    assert_eq(int, "%d", rb_is_full(&s.rb), 1);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), 7u);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), 0u);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 0);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf);
    assert_eq(size_t, "%zu", iov[0].iov_len, 7);

    ////////////////////////////////////////////////////////////////////////////

    rb_consume(&s.rb, 1);
    assert_eq(size_t, "%zu", s.rb.rb_head, 1);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 7);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 0);
    assert_eq(int, "%d", rb_is_full(&s.rb), 0);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), REALCAP - 1);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), 1u);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 7);
    assert_eq(size_t, "%zu", iov[0].iov_len, 1);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 1);
    assert_eq(size_t, "%zu", iov[0].iov_len, 6);

    ////////////////////////////////////////////////////////////////////////////

    rb_produce(&s.rb, 1);
    assert_eq(size_t, "%zu", s.rb.rb_head, 1);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 0);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 0);
    assert_eq(int, "%d", rb_is_full(&s.rb), 1);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), REALCAP);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), 0u);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 0);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 1);
    assert_eq(size_t, "%zu", iov[0].iov_len, 7);

    ////////////////////////////////////////////////////////////////////////////

    rb_consume(&s.rb, 3);
    assert_eq(size_t, "%zu", s.rb.rb_head, 4);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 0);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 0);
    assert_eq(int, "%d", rb_is_full(&s.rb), 0);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), 4u);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), 3u);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf);
    assert_eq(size_t, "%zu", iov[0].iov_len, 3);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 4);
    assert_eq(size_t, "%zu", iov[0].iov_len, 4);

    ////////////////////////////////////////////////////////////////////////////

    rb_produce(&s.rb, 3);
    assert_eq(size_t, "%zu", s.rb.rb_head, 4);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 3);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 0);
    assert_eq(int, "%d", rb_is_full(&s.rb), 1);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), REALCAP);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), 0u);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 0);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 2);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 4);
    assert_eq(size_t, "%zu", iov[0].iov_len, 4);
    assert_eq(void *, "%p", iov[1].iov_base, s.buf);
    assert_eq(size_t, "%zu", iov[1].iov_len, 3);

    ////////////////////////////////////////////////////////////////////////////

    rb_consume(&s.rb, 4);
    assert_eq(size_t, "%zu", s.rb.rb_head, 0);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 3);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 0);
    assert_eq(int, "%d", rb_is_full(&s.rb), 0);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), 3u);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), 4u);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 3);
    assert_eq(size_t, "%zu", iov[0].iov_len, 4);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[1].iov_base, s.buf);
    assert_eq(size_t, "%zu", iov[1].iov_len, 3);

    ////////////////////////////////////////////////////////////////////////////

    rb_consume(&s.rb, 1);
    assert_eq(size_t, "%zu", s.rb.rb_head, 1);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 3);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 0);
    assert_eq(int, "%d", rb_is_full(&s.rb), 0);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), 2u);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), 5u);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 3);
    assert_eq(size_t, "%zu", iov[0].iov_len, 5);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 1);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 1);
    assert_eq(size_t, "%zu", iov[0].iov_len, 2);

    ////////////////////////////////////////////////////////////////////////////

    rb_consume(&s.rb, 2);
    assert_eq(size_t, "%zu", s.rb.rb_head, 3);
    assert_eq(size_t, "%zu", s.rb.rb_tail, 3);

    assert_eq(int, "%d", rb_is_empty(&s.rb), 1);
    assert_eq(int, "%d", rb_is_full(&s.rb), 0);
    assert_eq(size_t, "%zu", rb_data_len_get(&s.rb), 0u);
    assert_eq(size_t, "%zu", rb_free_len_get(&s.rb), REALCAP);

    assert_eq(int, "%d", rb_freespace_iovec(&s.rb, iov), 2);
    assert_eq(void *, "%p", iov[0].iov_base, s.buf + 3);
    assert_eq(size_t, "%zu", iov[0].iov_len, 5);
    assert_eq(void *, "%p", iov[1].iov_base, s.buf);
    assert_eq(size_t, "%zu", iov[1].iov_len, 2);

    assert_eq(int, "%d", rb_data_iovec(&s.rb, iov), 0);

    ////////////////////////////////////////////////////////////////////////////

    puts("All tests done");
    return 0;
}