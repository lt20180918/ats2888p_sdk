# SPDX-License-Identifier: Apache-2.0

add_subdirectory_ifdef(CONFIG_RBUF_LIB	rbuf)
add_subdirectory_ifdef(CONFIG_ACTS_RING_BUFFER acts_ringbuf)
add_subdirectory_ifdef(CONFIG_ITERATOR iterator)
add_subdirectory_ifdef(CONFIG_MEMORY memory)