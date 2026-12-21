/**
 * @file ht_chain.c
 * @brief Реализация хеш-таблицы с разрешением коллизий методом цепочек
 */

#include "../include/methods/ht_chain.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

/**
 * @brief Ищет узел с заданным ключом в односвязном списке бакета
 *
 * @param[in] head     Голова списка бакета
 * @param[in] key      Искомый ключ
 * @param[in] cmp_func Функция сравнения ключей
 * @return Указатель на найденный узел или NULL, если ключ не найден
 */
static ht_chain_node_t *findChainNode(ht_chain_node_t *head,
                                      const void      *key,
                                      ht_cmp_func_t    cmp_func)
{
    ht_chain_node_t *curr_node = head;

    while (curr_node != NULL &&
           cmp_func(curr_node->key, key) != 0)
    {
        curr_node = curr_node->next;
    }

    return curr_node;
}

/**
 * @brief Ищет указатель на поле связи, ссылающееся на узел с заданным ключом
 *
 * @param[in] head_ptr Адрес указателя на голову списка бакета
 * @param[in] key      Искомый ключ
 * @param[in] cmp_func Функция сравнения ключей
 * @return Указатель на указатель найденного узла (или на NULL-терминатор списка)
 */
static ht_chain_node_t **findChainNodeLink(ht_chain_node_t **head_ptr,
                                           const void       *key,
                                           ht_cmp_func_t     cmp_func)
{
    ht_chain_node_t **node_link = head_ptr;

    while (*node_link != NULL &&
           cmp_func((*node_link)->key, key) != 0)
    {
        node_link = &((*node_link)->next);
    }

    return node_link;
}

/**
 * @brief Освобождает данные узла (если заданы деструкторы) и сам узел
 *
 * @param[in] table Указатель на хеш-таблицу с функциями освобождения
 * @param[in] node  Удаляемый узел
 */
static void freeChainNode(const ht_chain_t *table,
                          ht_chain_node_t  *node)
{
    if (table->free_key_func != NULL)
        table->free_key_func((void *)node->key);

    if (table->free_value_func != NULL)
        table->free_value_func(node->value);

    free(node);
}

/**
 * @brief Освобождает все узлы односвязного списка одного бакета
 *
 * @param[in] table Указатель на хеш-таблицу
 * @param[in] head  Голова списка бакета
 */
static void freeBucketList(const ht_chain_t *table,
                           ht_chain_node_t  *head)
{
    ht_chain_node_t *curr_node = head;

    while (curr_node != NULL)
    {
        ht_chain_node_t *next_node = curr_node->next;
        freeChainNode(table, curr_node);
        curr_node = next_node;
    }
}

/**
 * @brief Обновляет ключ и значение в существующем узле
 *
 * @param[in]     table Указатель на хеш-таблицу
 * @param[in,out] node  Обновляемый узел
 * @param[in]     key   Новый указатель на ключ
 * @param[in]     value Новый указатель на значение
 */
static void updateChainNode(const ht_chain_t *table,
                            ht_chain_node_t  *node,
                            const void       *key,
                            void             *value)
{
    if (table->free_key_func != NULL &&
        node->key != key)
    {
        table->free_key_func((void *)node->key);
    }

    if (table->free_value_func != NULL &&
        node->value != value)
    {
        table->free_value_func(node->value);
    }

    node->key   = key;
    node->value = value;
}

/**
 * @brief Переносит все узлы из одного старого бакета в новый массив бакетов
 *
 * @param[in,out] new_buckets Новый массив бакетов
 * @param[in]     new_cap     Размер нового массива бакетов
 * @param[in]     head        Голова списка старого бакета
 * @param[in]     hash_func   Функция хеширования ключей
 */
static void moveBucketNodes(ht_chain_node_t **new_buckets,
                            size_t            new_cap,
                            ht_chain_node_t  *head,
                            ht_hash_func_t    hash_func)
{
    ht_chain_node_t *curr_node = head;

    while (curr_node != NULL)
    {
        ht_chain_node_t *next_node = curr_node->next;
        size_t new_ind = hash_func(curr_node->key)
                         % new_cap;

        curr_node->next      = new_buckets[new_ind];
        new_buckets[new_ind] = curr_node;
        curr_node            = next_node;
    }
}

/**
 * @brief Перестраивает таблицу с новым количеством бакетов
 *
 * @param[in,out] table   Указатель на хеш-таблицу
 * @param[in]     new_cap Новое количество бакетов
 * @return Код результата операции
 */
static ht_status_t rehashChainTable(ht_chain_t *table,
                                    size_t      new_cap)
{
    ht_status_t status = HT_OK;

    ht_chain_node_t **new_buckets = NULL;

    if (new_cap <= table->cap)
        status = HT_ERR_INVALID_ARG;

    if (status == HT_OK)
        new_buckets = calloc(new_cap,
                             sizeof(ht_chain_node_t *));

    if (status == HT_OK &&
        new_buckets == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        for (size_t ind_bucket = 0;
                    ind_bucket < table->cap;
                    ind_bucket++)
        {
            moveBucketNodes(new_buckets,
                            new_cap,
                            table->buckets[ind_bucket],
                            table->hash_func);
        }

        free(table->buckets);
        table->buckets = new_buckets;
        table->cap     = new_cap;
    }

    return status;
}

/**
 * @brief Проверяет коэффициент заполнения и при необходимости расширяет таблицу
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @return Код результата операции
 */
static ht_status_t ensureChainCap(ht_chain_t *table)
{
    ht_status_t status = HT_OK;

    double next_load = (double)(table->size + 1)
                       / (double)table->cap;
    bool need_rehash = (next_load > table->max_load_factor);

    if (need_rehash &&
        table->cap > SIZE_MAX / 2)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK && need_rehash)
        status = rehashChainTable(table, table->cap * 2);

    return status;
}

/**
 * @brief Выделяет новый узел и вставляет его в начало подходящего бакета
 *
 * @param[in,out] table    Указатель на хеш-таблицу
 * @param[in]     key      Ключ нового элемента
 * @param[in]     value    Значение нового элемента
 * @param[in]     key_hash Предвычисленный хеш ключа
 * @return Код результата операции
 */
static ht_status_t addNewChainNode(ht_chain_t *table,
                                   const void *key,
                                   void       *value,
                                   size_t      key_hash)
{
    ht_status_t status = ensureChainCap(table);

    ht_chain_node_t *new_node = NULL;
    size_t ind_bucket         = 0;

    if (status == HT_OK)
        new_node = malloc(sizeof(ht_chain_node_t));

    if (status == HT_OK &&
        new_node == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        ind_bucket = key_hash % table->cap;

        new_node->key              = key;
        new_node->value            = value;
        new_node->next             = table->buckets[ind_bucket];
        table->buckets[ind_bucket] = new_node;
        table->size++;
    }

    return status;
}


ht_status_t initChainTable(ht_chain_t       **out_table,
                           const ht_config_t *config)
{
    ht_status_t status = HT_OK;

    ht_chain_t *table = NULL;

    if (out_table != NULL)
        *out_table = NULL;

    if (out_table == NULL ||
        config    == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK &&
        (config->initial_capacity == 0 ||
         config->max_load_factor <= 0.0 ||
         config->hash_func == NULL ||
         config->cmp_func == NULL))
    {
        status = HT_ERR_INVALID_ARG;
    }

    if (status == HT_OK)
        table = calloc(1, sizeof(ht_chain_t));

    if (status == HT_OK &&
        table == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
        table->buckets = calloc(config->initial_capacity,
                                sizeof(ht_chain_node_t *));

    if (status == HT_OK &&
        table->buckets == NULL)
    {
        free(table);
        table  = NULL;
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        table->cap             = config->initial_capacity;
        table->size            = 0;
        table->max_load_factor = config->max_load_factor;
        table->hash_func       = config->hash_func;
        table->cmp_func        = config->cmp_func;
        table->free_key_func   = config->free_key_func;
        table->free_value_func = config->free_value_func;
        *out_table             = table;
    }

    return status;
}


ht_status_t insertChainTable(ht_chain_t *table,
                             const void *key,
                             void       *value)
{
    ht_status_t status = HT_OK;

    ht_chain_node_t *existing_node = NULL;

    size_t ind_bucket = 0;
    size_t key_hash   = 0;

    if (table == NULL ||
        key   == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        key_hash   = table->hash_func(key);
        ind_bucket = key_hash % table->cap;

        existing_node = findChainNode(table->buckets[ind_bucket],
                                      key,
                                      table->cmp_func);
    }

    if (status == HT_OK &&
        existing_node != NULL)
    {
        updateChainNode(table, existing_node, key, value);
    }

    if (status == HT_OK &&
        existing_node == NULL)
    {
        status = addNewChainNode(table, key, value, key_hash);
    }

    return status;
}


ht_status_t findChainTable(const ht_chain_t *table,
                           const void       *key,
                           void            **out_value)
{
    ht_status_t status = HT_OK;

    ht_chain_node_t *found_node = NULL;
    size_t ind_bucket           = 0;

    if (table     == NULL ||
        key       == NULL ||
        out_value == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        *out_value = NULL;
        ind_bucket = table->hash_func(key)
                     % table->cap;

        found_node = findChainNode(table->buckets[ind_bucket],
                                   key,
                                   table->cmp_func);
    }

    if (status == HT_OK &&
        found_node == NULL)
    {
        status = HT_ERR_KEY_NOT_FOUND;
    }

    if (status == HT_OK)
        *out_value = found_node->value;

    return status;
}


ht_status_t removeChainTable(ht_chain_t *table,
                             const void *key)
{
    ht_status_t status = HT_OK;

    ht_chain_node_t **node_link = NULL;
    size_t ind_bucket           = 0;

    if (table == NULL ||
        key   == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        ind_bucket = table->hash_func(key)
                     % table->cap;

        node_link = findChainNodeLink(&table->buckets[ind_bucket],
                                      key,
                                      table->cmp_func);
    }

    if (status == HT_OK &&
        *node_link == NULL)
    {
        status = HT_ERR_KEY_NOT_FOUND;
    }

    if (status == HT_OK)
    {
        ht_chain_node_t *del_node = *node_link;
        *node_link = del_node->next;
        freeChainNode(table, del_node);
        table->size--;
    }

    return status;
}


ht_status_t destroyChainTable(ht_chain_t **table)
{
    ht_status_t status = HT_OK;

    ht_chain_t *del_table = NULL;

    if (table == NULL)
        status = HT_ERR_NULL_PTR;

    if (status == HT_OK && *table != NULL)
    {
        del_table = *table;

        for (size_t ind_bucket = 0;
                    ind_bucket < del_table->cap;
                    ind_bucket++)
        {
            freeBucketList(del_table,
                           del_table->buckets[ind_bucket]);
        }

        free(del_table->buckets);
        free(del_table);
        *table = NULL;
    }

    return status;
}