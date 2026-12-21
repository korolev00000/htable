#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "htable.h"

size_t g_alloc_count = 0;
size_t g_free_count  = 0;

int *alloc_int(int val)
{
    int *ptr = malloc(sizeof(int));
    assert(ptr != NULL);
    *ptr = val;
    g_alloc_count++;
    return ptr;
}

void tracked_free(void *ptr)
{
    free(ptr);
    g_free_count++;
}

size_t hash_int(const void *key)
{
    uint64_t x = (uint64_t)(*(const int *)key);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    x = x ^ (x >> 31);
    return (size_t)x;
}

size_t step_hash_int(const void *key)
{
    uint64_t x = (uint64_t)(*(const int *)key) ^ 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    x = x ^ (x >> 31);
    return (size_t)x;
}

size_t hash_const(const void *key)
{
    (void)key;
    return 42;
}

int cmp_int(const void *a, const void *b)
{
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (va > vb) - (va < vb);
}

ht_config_t make_base_config(size_t init_cap,
                             double max_lf)
{
    ht_config_t cfg;
    cfg.initial_capacity  = init_cap;
    cfg.max_load_factor   = max_lf;
    cfg.max_probe_dist    = 0;
    cfg.overflow_capacity = 0;
    cfg.hash_func         = hash_int;
    cfg.step_hash_func    = step_hash_int;
    cfg.cmp_func          = cmp_int;
    cfg.free_key_func     = tracked_free;
    cfg.free_value_func   = tracked_free;
    
    return cfg;
}

void test_invalid_args(ht_method_t method)
{
    htable_t *tbl = NULL;
    ht_config_t cfg = make_base_config(8, 0.75);
    void *val = NULL;
    int dummy = 1;

    assert(initHashTable(NULL, method, &cfg) == HT_ERR_NULL_PTR);
    assert(initHashTable(&tbl, method, NULL) == HT_ERR_NULL_PTR);

    cfg.initial_capacity = 0;
    assert(initHashTable(&tbl, method, &cfg) == HT_ERR_INVALID_ARG);
    assert(tbl == NULL);

    cfg = make_base_config(8, 0.0);
    assert(initHashTable(&tbl, method, &cfg) == HT_ERR_INVALID_ARG);

    if (method != HT_METHOD_CHAIN)
    {
        cfg = make_base_config(8, 1.0);
        assert(initHashTable(&tbl, method, &cfg) == HT_ERR_INVALID_ARG);
    }

    cfg = make_base_config(8, 0.75);
    cfg.hash_func = NULL;
    assert(initHashTable(&tbl, method, &cfg) == HT_ERR_INVALID_ARG);

    cfg = make_base_config(8, 0.75);
    cfg.cmp_func = NULL;
    assert(initHashTable(&tbl, method, &cfg) == HT_ERR_INVALID_ARG);

    if (method == HT_METHOD_DOUBLE_HASH)
    {
        cfg = make_base_config(8, 0.75);
        cfg.step_hash_func = NULL;
        assert(initHashTable(&tbl, method, &cfg) == HT_ERR_INVALID_ARG);
    }

    assert(insertHashTable(NULL, &dummy, &dummy) == HT_ERR_NULL_PTR);
    assert(findHashTable(NULL, &dummy, &val) == HT_ERR_NULL_PTR);
    assert(removeHashTable(NULL, &dummy) == HT_ERR_NULL_PTR);
    assert(destroyHashTable(NULL) == HT_ERR_NULL_PTR);
    assert(getHashTableSize(NULL) == 0);
    assert(getHashTableCap(NULL) == 0);
}

void test_basic_crud(ht_method_t method)
{
    const int n = 1000;
    ht_config_t cfg = make_base_config(8, 0.75);
    htable_t *tbl = NULL;

    g_alloc_count = 0;
    g_free_count  = 0;

    assert(initHashTable(&tbl, method, &cfg) == HT_OK);
    assert(tbl != NULL);
    assert(getHashTableSize(tbl) == 0);

    for (int i = 0; i < n; i++)
        assert(insertHashTable(tbl, alloc_int(i), alloc_int(i * 10)) == HT_OK);
    assert(getHashTableSize(tbl) == (size_t)n);

    // Проверка поиска всех вставленных ключей
    for (int i = 0; i < n; i++)
    {
        void *out = NULL;
        assert(findHashTable(tbl, &i, &out) == HT_OK);
        assert(out != NULL && *(int *)out == i * 10);
    }

    // Обновление существующих ключей
    for (int i = 0; i < n; i += 2)
        assert(insertHashTable(tbl, alloc_int(i), alloc_int(i * 100 + 7)) == HT_OK);
    assert(getHashTableSize(tbl) == (size_t)n);

    for (int i = 0; i < n; i++)
    {
        void *out = NULL;
        int expected = (i % 2 == 0) ? (i * 100 + 7) : (i * 10);
        assert(findHashTable(tbl, &i, &out) == HT_OK);
        assert(*(int *)out == expected);
    }

    // Поиск и удаление отсутствующего ключа
    {
        int missing = n + 500;
        void *out = (void *)0x1;
        assert(findHashTable(tbl, &missing, &out) == HT_ERR_KEY_NOT_FOUND);
        assert(out == NULL);
        assert(removeHashTable(tbl, &missing) == HT_ERR_KEY_NOT_FOUND);
    }

    // Удаление половины элементов
    for (int i = 0; i < n; i += 2)
    {
        assert(removeHashTable(tbl, &i) == HT_OK);
        assert(removeHashTable(tbl, &i) == HT_ERR_KEY_NOT_FOUND);
    }
    assert(getHashTableSize(tbl) == (size_t)(n / 2));

    for (int i = 0; i < n; i++)
    {
        void *out = NULL;
        if (i % 2 == 0)
        {
            assert(findHashTable(tbl, &i, &out) == HT_ERR_KEY_NOT_FOUND);
        }
        else
        {
            assert(findHashTable(tbl, &i, &out) == HT_OK);
            assert(*(int *)out == i * 10);
        }
    }

    assert(destroyHashTable(&tbl) == HT_OK);
    assert(tbl == NULL);
    assert(g_alloc_count == g_free_count);
}

static void test_rehash_and_churn(ht_method_t method)
{
    const int n = 4000;
    ht_config_t cfg = make_base_config(4, 0.70);
    htable_t *tbl = NULL;

    g_alloc_count = 0;
    g_free_count  = 0;

    assert(initHashTable(&tbl, method, &cfg) == HT_OK);

    for (int i = 0; i < n; i++)
        assert(insertHashTable(tbl, alloc_int(i), alloc_int(i + 1)) == HT_OK);
    assert(getHashTableSize(tbl) == (size_t)n);

    // Удаляем первые 3000 ключей
    for (int i = 0; i < 3000; i++)
        assert(removeHashTable(tbl, &i) == HT_OK);
    assert(getHashTableSize(tbl) == (size_t)(n - 3000));

    // Вставляем 3000 новых ключей поверх маркеров удаления / освобожденных слотов
    for (int i = n; i < n + 3000; i++)
        assert(insertHashTable(tbl, alloc_int(i), alloc_int(i + 1)) == HT_OK);
    assert(getHashTableSize(tbl) == (size_t)n);

    for (int i = 0; i < n + 3000; i++)
    {
        void *out = NULL;
        if (i < 3000)
            assert(findHashTable(tbl, &i, &out) == HT_ERR_KEY_NOT_FOUND);
        else
        {
            assert(findHashTable(tbl, &i, &out) == HT_OK);
            assert(*(int *)out == i + 1);
        }
    }

    assert(destroyHashTable(&tbl) == HT_OK);
    assert(g_alloc_count == g_free_count);
}

static void test_degenerate_hash(ht_method_t method)
{
    const int n = 200;
    ht_config_t cfg = make_base_config(8, 0.75);
    htable_t *tbl = NULL;

    cfg.hash_func         = hash_const;
    cfg.step_hash_func    = hash_const;
    cfg.max_probe_dist    = 4;
    cfg.overflow_capacity = 8;

    g_alloc_count = 0;
    g_free_count  = 0;

    assert(initHashTable(&tbl, method, &cfg) == HT_OK);

    for (int i = 0; i < n; i++)
        assert(insertHashTable(tbl, alloc_int(i), alloc_int(i * 3)) == HT_OK);
    assert(getHashTableSize(tbl) == (size_t)n);

    // Обновление при полной коллизии
    for (int i = 0; i < n; i += 5)
        assert(insertHashTable(tbl, alloc_int(i), alloc_int(i * 9)) == HT_OK);

    for (int i = 0; i < n; i++)
    {
        void *out = NULL;
        int expected = (i % 5 == 0) ? (i * 9) : (i * 3);
        assert(findHashTable(tbl, &i, &out) == HT_OK);
        assert(*(int *)out == expected);
    }

    // Удаляем элементы из разных частей таблицы/буфера
    for (int i = 0; i < n; i += 3)
        assert(removeHashTable(tbl, &i) == HT_OK);

    for (int i = 0; i < n; i++)
    {
        void *out = NULL;
        if (i % 3 == 0)
            assert(findHashTable(tbl, &i, &out) == HT_ERR_KEY_NOT_FOUND);
        else
        {
            int expected = (i % 5 == 0) ? (i * 9) : (i * 3);
            assert(findHashTable(tbl, &i, &out) == HT_OK);
            assert(*(int *)out == expected);
        }
    }

    assert(destroyHashTable(&tbl) == HT_OK);
    assert(g_alloc_count == g_free_count);
}

int main(void)
{
    const ht_method_t methods[4] = {
        HT_METHOD_CHAIN,
        HT_METHOD_DOUBLE_HASH,
        HT_METHOD_ROBIN_HOOD,
        HT_METHOD_BOUNDED_RH
    };
    const char *names[4] = {
        "HT_METHOD_CHAIN",
        "HT_METHOD_DOUBLE_HASH",
        "HT_METHOD_ROBIN_HOOD",
        "HT_METHOD_BOUNDED_RH"
    };

    // Проверка недопустимого значения enum метода
    {
        htable_t *tbl = NULL;
        ht_config_t cfg = make_base_config(8, 0.75);
        assert(initHashTable(&tbl, (ht_method_t)99, &cfg) == HT_ERR_INVALID_ARG);
    }

    for (size_t i = 0; i < 4; i++)
    {
        printf("Testing %s... ", names[i]);
        fflush(stdout);
        test_invalid_args(methods[i]);
        test_basic_crud(methods[i]);
        test_rehash_and_churn(methods[i]);
        test_degenerate_hash(methods[i]);
        printf("OK\n");
    }

    printf("All unit tests passed without errors!\n");
}