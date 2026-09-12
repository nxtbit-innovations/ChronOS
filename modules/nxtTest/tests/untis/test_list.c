/****************************************************************************
 * @file    test_list.c
 * @brief   Unit tests for the intrusive doubly linked list.
 ****************************************************************************/

#include "nxt_test.h"
#include "nxt_list.h"

#include <stddef.h>

#define LIST_TEST_CONTAINER_OF(pointer, type, member) \
    ((type *)((uint8_t *)(pointer) - offsetof(type, member)))

/* Keep test nodes separate from the list object to verify intrusive links. */
typedef struct
{
    uint32_t value;
    nxt_list_node_t node;
} list_test_item_t;

static void list_test_assert_order(
        const nxt_list_t *list,
        const uint32_t *expected,
        uint32_t expected_size)
{
    const nxt_list_node_t *node = list->head;
    const nxt_list_node_t *previous = NULL;

    NXT_TEST_ASSERT(list->size == expected_size);

    for (uint32_t index = 0; index < expected_size; index++)
    {
        const list_test_item_t *item =
            LIST_TEST_CONTAINER_OF(node, list_test_item_t, node);

        NXT_TEST_ASSERT_NOT_NULL(node);
        NXT_TEST_ASSERT(item->value == expected[index]);
        NXT_TEST_ASSERT(node->prev == previous);
        previous = node;
        node = node->next;
    }

    NXT_TEST_ASSERT(node == NULL);
    NXT_TEST_ASSERT(list->tail == previous);
}

static void list_test_init(void)
{
    nxt_list_t list;

    nxt_list_init(&list);

    NXT_TEST_ASSERT(list.head == NULL);
    NXT_TEST_ASSERT(list.tail == NULL);
    NXT_TEST_ASSERT(list.size == 0U);
    NXT_TEST_ASSERT(nxt_list_is_empty(&list));
}

static void list_test_push_back(void)
{
    nxt_list_t list;
    list_test_item_t first = { .value = 1U };
    list_test_item_t second = { .value = 2U };
    const uint32_t expected[] = { 1U, 2U };

    nxt_list_init(&list);
    nxt_list_push_back(&list, &first.node);
    nxt_list_push_back(&list, &second.node);

    list_test_assert_order(&list, expected, 2U);
    NXT_TEST_ASSERT(list.head == &first.node);
    NXT_TEST_ASSERT(list.tail == &second.node);
    NXT_TEST_ASSERT(first.node.next == &second.node);
    NXT_TEST_ASSERT(second.node.prev == &first.node);
}

static void list_test_push_front(void)
{
    nxt_list_t list;
    list_test_item_t first = { .value = 1U };
    list_test_item_t second = { .value = 2U };
    const uint32_t expected[] = { 2U, 1U };

    nxt_list_init(&list);
    nxt_list_push_front(&list, &first.node);
    nxt_list_push_front(&list, &second.node);

    list_test_assert_order(&list, expected, 2U);
    NXT_TEST_ASSERT(list.head == &second.node);
    NXT_TEST_ASSERT(list.tail == &first.node);
}

static void list_test_insert_before(void)
{
    nxt_list_t list;
    list_test_item_t first = { .value = 1U };
    list_test_item_t middle = { .value = 2U };
    list_test_item_t last = { .value = 3U };
    const uint32_t expected[] = { 1U, 2U, 3U };

    nxt_list_init(&list);
    nxt_list_push_back(&list, &first.node);
    nxt_list_push_back(&list, &last.node);
    nxt_list_insert_before(&list, &last.node, &middle.node);

    list_test_assert_order(&list, expected, 3U);
    NXT_TEST_ASSERT(middle.node.prev == &first.node);
    NXT_TEST_ASSERT(middle.node.next == &last.node);
}

static void list_test_remove_boundaries(void)
{
    nxt_list_t list;
    list_test_item_t first = { .value = 1U };
    list_test_item_t middle = { .value = 2U };
    list_test_item_t last = { .value = 3U };
    const uint32_t remaining_after_first[] = { 2U, 3U };
    const uint32_t remaining_after_middle[] = { 3U };

    nxt_list_init(&list);
    nxt_list_push_back(&list, &first.node);
    nxt_list_push_back(&list, &middle.node);
    nxt_list_push_back(&list, &last.node);

    nxt_list_remove(&list, &first.node);
    list_test_assert_order(&list, remaining_after_first, 2U);
    NXT_TEST_ASSERT(list.head == &middle.node);
    NXT_TEST_ASSERT(first.node.prev == NULL);
    NXT_TEST_ASSERT(first.node.next == &middle.node);

    nxt_list_remove(&list, &middle.node);
    list_test_assert_order(&list, remaining_after_middle, 1U);
    NXT_TEST_ASSERT(list.head == &last.node);
    NXT_TEST_ASSERT(list.tail == &last.node);

    nxt_list_remove(&list, &last.node);
    NXT_TEST_ASSERT(list.head == NULL);
    NXT_TEST_ASSERT(list.tail == NULL);
    NXT_TEST_ASSERT(list.size == 0U);
    NXT_TEST_ASSERT(nxt_list_is_empty(&list));
}

static void list_test_pop_front(void)
{
    nxt_list_t list;
    list_test_item_t first = { .value = 1U };
    list_test_item_t second = { .value = 2U };
    nxt_list_node_t *popped;

    nxt_list_init(&list);
    nxt_list_push_back(&list, &first.node);
    nxt_list_push_back(&list, &second.node);

    popped = nxt_list_pop_front(&list);
    NXT_TEST_ASSERT(popped == &first.node);
    NXT_TEST_ASSERT(list.head == &second.node);
    NXT_TEST_ASSERT(list.tail == &second.node);
    NXT_TEST_ASSERT(list.size == 1U);

    popped = nxt_list_pop_front(&list);
    NXT_TEST_ASSERT(popped == &second.node);
    NXT_TEST_ASSERT(nxt_list_is_empty(&list));

    popped = nxt_list_pop_front(&list);
    NXT_TEST_ASSERT(popped == NULL);
    NXT_TEST_ASSERT(list.size == 0U);
}

NXT_TEST_DEFINE(test_list_init)
=
{
    .id       = NXT_TEST_LIST_INIT,
    .name     = "list_init",
    .setup    = NULL,
    .run      = list_test_init,
    .teardown = NULL
};

NXT_TEST_DEFINE(test_list_push_back)
=
{
    .id       = NXT_TEST_LIST_PUSH_BACK,
    .name     = "list_push_back",
    .setup    = NULL,
    .run      = list_test_push_back,
    .teardown = NULL
};

NXT_TEST_DEFINE(test_list_push_front)
=
{
    .id       = NXT_TEST_LIST_PUSH_FRONT,
    .name     = "list_push_front",
    .setup    = NULL,
    .run      = list_test_push_front,
    .teardown = NULL
};

NXT_TEST_DEFINE(test_list_insert_before)
=
{
    .id       = NXT_TEST_LIST_INSERT_BEFORE,
    .name     = "list_insert_before",
    .setup    = NULL,
    .run      = list_test_insert_before,
    .teardown = NULL
};

NXT_TEST_DEFINE(test_list_remove_boundaries)
=
{
    .id       = NXT_TEST_LIST_REMOVE,
    .name     = "list_remove_boundaries",
    .setup    = NULL,
    .run      = list_test_remove_boundaries,
    .teardown = NULL
};

NXT_TEST_DEFINE(test_list_pop_front)
=
{
    .id       = NXT_TEST_LIST_POP_FRONT,
    .name     = "list_pop_front",
    .setup    = NULL,
    .run      = list_test_pop_front,
    .teardown = NULL
};

void nxt_test_list_register(void)
{
    NXT_REGISTER_TEST(test_list_init);
    NXT_REGISTER_TEST(test_list_push_back);
    NXT_REGISTER_TEST(test_list_push_front);
    NXT_REGISTER_TEST(test_list_insert_before);
    NXT_REGISTER_TEST(test_list_remove_boundaries);
    NXT_REGISTER_TEST(test_list_pop_front);
}
