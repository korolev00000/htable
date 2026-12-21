/**
 * @file htable.c
 * @brief Реализация общего диспетчера библиотеки хеш-таблиц.
 */

#include "../include/htable.h"

#include "../include/methods/ht_chain.h"
#include "../include/methods/ht_double_hash.h"
#include "../include/methods/ht_robin_hood.h"
#include "../include/methods/ht_bounded_rh.h"

#include <stdlib.h>

/**
 * @struct htable
 * @brief Внутренняя структура-обёртка универсальной хеш-таблицы.
 */
struct htable {
    ht_method_t method; ///< Выбранный метод разрешения коллизий.
    void       *impl;   ///< Указатель на структуру конкретной реализации.
};

/**
 * @brief Создаёт внутреннюю структуру хеш-таблицы для заданного метода.
 *
 * @param[in]  method   Выбранный способ разрешения коллизий.
 * @param[in]  config   Параметры инициализации таблицы.
 * @param[out] out_impl Адрес указателя для сохранения созданной реализации.
 * @return Код результата операции (ht_status_t).
 */
static ht_status_t initTableImpl(ht_method_t        method,
                                 const ht_config_t *config,
                                 void             **out_impl)
{
    ht_status_t status = HT_OK;

    ht_chain_t*  chain_table   = NULL;
    ht_double_t* double_table  = NULL;
    ht_robin_hood_t* rh_table  = NULL;
    ht_bounded_rh_t* brh_table = NULL;

    *out_impl = NULL;

    switch (method)
    {
    case HT_METHOD_CHAIN:
        status = initChainTable(&chain_table, config);
        *out_impl = chain_table;
        break;

    case HT_METHOD_DOUBLE_HASH:
        status = initDoubleTable(&double_table, config);
        *out_impl = double_table;
        break;

    case HT_METHOD_ROBIN_HOOD:
        status = initRobinHoodTable(&rh_table, config);
        *out_impl = rh_table;
        break;

    case HT_METHOD_BOUNDED_RH:
        status = initBoundedRhTable(&brh_table, config);
        *out_impl = brh_table;
        break;

    default:
        status = HT_ERR_INVALID_ARG;
        break;
    }

    return status;
}

/**
 * @brief Освобождает внутреннюю структуру конкретной реализации хеш-таблицы.
 *
 * @param[in]     method Метод разрешения коллизий таблицы.
 * @param[in,out] impl   Адрес указателя на структуру реализации.
 * @return Код результата операции (ht_status_t).
 */
static ht_status_t destroyTableImpl(ht_method_t   method,
                                    void        **impl)
{
    ht_status_t status = HT_OK;

    ht_chain_t*  chain_table   = NULL;
    ht_double_t* double_table  = NULL;
    ht_robin_hood_t* rh_table  = NULL;
    ht_bounded_rh_t* brh_table = NULL;

    switch (method)
    {
    case HT_METHOD_CHAIN:
        chain_table = (ht_chain_t *)(*impl);
        status = destroyChainTable(&chain_table);
        *impl = chain_table;
        break;

    case HT_METHOD_DOUBLE_HASH:
        double_table = (ht_double_t *)(*impl);
        status = destroyDoubleTable(&double_table);
        *impl = double_table;
        break;

    case HT_METHOD_ROBIN_HOOD:
        rh_table = (ht_robin_hood_t *)(*impl);
        status = destroyRobinHoodTable(&rh_table);
        *impl = rh_table;
        break;

    case HT_METHOD_BOUNDED_RH:
        brh_table = (ht_bounded_rh_t *)(*impl);
        status = destroyBoundedRhTable(&brh_table);
        *impl = brh_table;
        break;

    default:
        status = HT_ERR_INVALID_ARG;
        break;
    }

    return status;
}

ht_status_t initHashTable(htable_t          **out_table,
                          ht_method_t         method,
                          const ht_config_t  *config)
{
    ht_status_t status = HT_OK;

    htable_t* table = NULL;
    void*     impl  = NULL;

    if (out_table != NULL)
        *out_table = NULL;

    if (out_table == NULL ||
        config == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
        status = initTableImpl(method, config, &impl);

    if (status == HT_OK)
        table = calloc(1, sizeof(htable_t));

    if (status == HT_OK &&
        table  == NULL)
    {
        destroyTableImpl(method, &impl);
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        table->method = method;
        table->impl   = impl;
        *out_table    = table;
    }

    return status;
}

ht_status_t insertHashTable(htable_t   *table,
                            const void *key,
                            void       *value)
{
    ht_status_t status = HT_OK;

    if (table       == NULL ||
        table->impl == NULL ||
        key         == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        switch (table->method)
        {
        case HT_METHOD_CHAIN:
            status = insertChainTable((ht_chain_t *)table->impl,
                                      key,
                                      value);
            break;

        case HT_METHOD_DOUBLE_HASH:
            status = insertDoubleTable((ht_double_t *)table->impl,
                                       key,
                                       value);
            break;

        case HT_METHOD_ROBIN_HOOD:
            status = insertRobinHoodTable((ht_robin_hood_t *)table->impl,
                                           key,
                                           value);
            break;

        case HT_METHOD_BOUNDED_RH:
            status = insertBoundedRhTable((ht_bounded_rh_t *)table->impl,
                                          key,
                                          value);
            break;

        default:
            status = HT_ERR_INVALID_ARG;
            break;
        }
    }

    return status;
}

ht_status_t findHashTable(const htable_t *table,
                          const void     *key,
                          void          **out_value)
{
    ht_status_t status = HT_OK;

    if (out_value != NULL)
        *out_value = NULL;

    if (table       == NULL ||
        table->impl == NULL ||
        key         == NULL ||
        out_value   == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        switch (table->method)
        {
        case HT_METHOD_CHAIN:
            status = findChainTable((const ht_chain_t *)table->impl,
                                    key,
                                    out_value);
            break;

        case HT_METHOD_DOUBLE_HASH:
            status = findDoubleTable((const ht_double_t *)table->impl,
                                     key,
                                     out_value);
            break;

        case HT_METHOD_ROBIN_HOOD:
            status = findRobinHoodTable((const ht_robin_hood_t *)table->impl,
                                        key,
                                        out_value);
            break;

        case HT_METHOD_BOUNDED_RH:
            status = findBoundedRhTable((const ht_bounded_rh_t *)table->impl,
                                        key,
                                        out_value);
            break;

        default:
            status = HT_ERR_INVALID_ARG;
            break;
        }
    }

    return status;
}

ht_status_t removeHashTable(htable_t   *table,
                            const void *key)
{
    ht_status_t status = HT_OK;

    if (table       == NULL ||
        table->impl == NULL ||
        key         == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        switch (table->method)
        {
        case HT_METHOD_CHAIN:
            status = removeChainTable((ht_chain_t *)table->impl,
                                      key);
            break;

        case HT_METHOD_DOUBLE_HASH:
            status = removeDoubleTable((ht_double_t *)table->impl,
                                       key);
            break;

        case HT_METHOD_ROBIN_HOOD:
            status = removeRobinHoodTable((ht_robin_hood_t *)table->impl,
                                          key);
            break;

        case HT_METHOD_BOUNDED_RH:
            status = removeBoundedRhTable((ht_bounded_rh_t *)table->impl,
                                          key);
            break;

        default:
            status = HT_ERR_INVALID_ARG;
            break;
        }
    }

    return status;
}

ht_status_t destroyHashTable(htable_t** table)
{
    ht_status_t status = HT_OK;

    htable_t *target = NULL;
    if (table == NULL)
        status = HT_ERR_NULL_PTR;

    if (status == HT_OK && *table != NULL)
    {
        target = *table;
        status = destroyTableImpl(target->method,
                                  &target->impl);
        free(target);
        *table = NULL;
    }

    return status;
}

size_t getHashTableSize(const htable_t* table)
{
    size_t size = 0;

    if (table       != NULL &&
        table->impl != NULL)
    {
        switch (table->method)
        {
        case HT_METHOD_CHAIN:
            size = ((const ht_chain_t *)table->impl)->size;
            break;

        case HT_METHOD_DOUBLE_HASH:
            size = ((const ht_double_t *)table->impl)->size;
            break;

        case HT_METHOD_ROBIN_HOOD:
            size = ((const ht_robin_hood_t *)table->impl)->size;
            break;

        case HT_METHOD_BOUNDED_RH:
            size = ((const ht_bounded_rh_t *)table->impl)->main_size +
                   ((const ht_bounded_rh_t *)table->impl)->over_slots_size;
            break;

        default:
            size = 0;
            break;
        }
    }

    return size;
}

size_t getHashTableCap(const htable_t* table)
{
    size_t capacity = 0;

    if (table       != NULL &&
        table->impl != NULL)
    {
        switch (table->method)
        {
        case HT_METHOD_CHAIN:
            capacity = ((const ht_chain_t *)table->impl)->cap;
            break;

        case HT_METHOD_DOUBLE_HASH:
            capacity = ((const ht_double_t *)table->impl)->cap;
            break;

        case HT_METHOD_ROBIN_HOOD:
            capacity = ((const ht_robin_hood_t *)table->impl)->cap;
            break;

        case HT_METHOD_BOUNDED_RH:
            capacity = ((const ht_bounded_rh_t *)table->impl)->cap;
            break;

        default:
            capacity = 0;
            break;
        }
    }

    return capacity;
}