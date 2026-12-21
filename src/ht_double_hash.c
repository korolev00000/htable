/**
 * @file ht_double_hash.c
 * @brief Реализация хеш-таблицы с разрешением коллизий методом двойного хеширования
 */

#include "../include/methods/ht_double_hash.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

/**
 * @brief Вычисляет ближайшую степень двойки, не меньшую requested_cap (минимум 2)
 *
 * Ёмкость в виде степени двойки в паре с нечётным шагом гарантирует обход
 * всех ячеек таблицы без зацикливания
 *
 * @param[in] requested_cap Запрошенная начальная ёмкость
 * @return Выровненная ёмкость или 0 при риске переполнения size_t
 */
static size_t computePowerOfTwoCap(size_t requested_cap)
{
    size_t cap = 2;

    if (requested_cap > SIZE_MAX / 4)
        cap = 0;

    while (cap != 0 &&
           cap < requested_cap)
    {
        cap *= 2;
    }

    return cap;
}

/**
 * @brief Вычисляет нечётный шаг пробирования по значению второй хеш-функции
 *
 * @param[in] step_hash Предвычисленный хеш второй хеш-функции
 * @param[in] cap       Текущая ёмкость таблицы (степень двойки)
 * @return Нечётный шаг в диапазоне [1, cap - 1]
 */
static size_t computeDoubleStep(size_t step_hash,
                                size_t cap)
{
    return (step_hash % cap) | (size_t)1;
}

/**
 * @brief Проверяет, содержит ли ячейка активный элемент с искомым ключом
 *
 * @param[in] table Указатель на хеш-таблицу
 * @param[in] ind   Индекс проверяемой ячейки
 * @param[in] key   Искомый ключ
 * @return true, если ячейка занята и ключи совпадают, иначе false
 */
static bool isMatchingDoubleSlot(const ht_double_t *table,
                                 size_t             ind,
                                 const void        *key)
{
    bool is_occupied = (table->slots[ind].state == HT_DOUBLE_SLOT_OCCUPIED);
    return is_occupied && (table->cmp_func(table->slots[ind].key, key) == 0);
}

/**
 * @brief Ищет индекс активной ячейки с заданным ключом
 *
 * @param[in]  table     Указатель на хеш-таблицу
 * @param[in]  key       Искомый ключ
 * @param[in]  key_hash  Предвычисленный хеш основной хеш-функции
 * @param[in]  step_hash Предвычисленный хеш второй хеш-функции
 * @param[out] out_ind   Индекс найденной ячейки (записывается при успехе)
 * @return true, если ключ найден, иначе false
 */
static bool findDoubleSlotInd(const ht_double_t *table,
                              const void        *key,
                              size_t             key_hash,
                              size_t             step_hash,
                              size_t            *out_ind)
{
    size_t ind   = key_hash % table->cap;
    size_t step  = computeDoubleStep(step_hash, table->cap);
    size_t probe = 0;
    bool found   = false;
    bool stopped = false;

    while (probe < table->cap &&
           !found &&
           !stopped)
    {
        found   = isMatchingDoubleSlot(table, ind, key);
        stopped = (table->slots[ind].state == HT_DOUBLE_SLOT_EMPTY);

        if (!found && !stopped)
        {
            ind = (ind + step) % table->cap;
            probe++;
        }
    }

    if (found)
        *out_ind = ind;

    return found;
}

/**
 * @brief Ищет первую свободную (EMPTY или DELETED) ячейку для нового ключа
 *
 * @param[in]  table     Указатель на хеш-таблицу
 * @param[in]  key_hash  Предвычисленный хеш основной хеш-функции
 * @param[in]  step_hash Предвычисленный хеш второй хеш-функции
 * @param[out] out_ind   Индекс свободной ячейки (записывается при успехе)
 * @return true, если свободная ячейка найдена, иначе false
 */
static bool findFreeDoubleSlot(const ht_double_t *table,
                               size_t             key_hash,
                               size_t             step_hash,
                               size_t            *out_ind)
{
    size_t ind   = key_hash % table->cap;
    size_t step  = computeDoubleStep(step_hash, table->cap);
    size_t probe = 0;
    bool found   = false;

    while (probe < table->cap &&
           !found)
    {
        found = (table->slots[ind].state != HT_DOUBLE_SLOT_OCCUPIED);

        if (!found)
        {
            ind = (ind + step) % table->cap;
            probe++;
        }
    }

    if (found)
        *out_ind = ind;

    return found;
}

/**
 * @brief Вызывает пользовательские деструкторы для ключа и значения ячейки
 *
 * @param[in]     table Указатель на хеш-таблицу
 * @param[in,out] slot  Ячейка, данные которой освобождаются
 */
static void freeDoubleSlotData(const ht_double_t *table,
                               ht_double_slot_t  *slot)
{
    if (table->free_key_func != NULL)
        table->free_key_func((void *)slot->key);

    if (table->free_value_func != NULL)
        table->free_value_func(slot->value);
}

/**
 * @brief Освобождает данные ячейки, если она занята активным элементом
 *
 * @param[in]     table Указатель на хеш-таблицу
 * @param[in,out] slot  Проверяемая ячейка
 */
static void freeDoubleSlot(const ht_double_t *table,
                           ht_double_slot_t  *slot)
{
    if (slot->state == HT_DOUBLE_SLOT_OCCUPIED)
        freeDoubleSlotData(table, slot);
}

/**
 * @brief Обновляет ключ и значение в уже занятой ячейке
 *
 * @param[in]     table Указатель на хеш-таблицу
 * @param[in,out] slot  Обновляемая ячейка
 * @param[in]     key   Новый указатель на ключ
 * @param[in]     value Новый указатель на значение
 */
static void updateDoubleSlot(const ht_double_t *table,
                             ht_double_slot_t  *slot,
                             const void        *key,
                             void              *value)
{
    if (table->free_key_func != NULL &&
        slot->key != key)
    {
        table->free_key_func((void *)slot->key);
    }

    if (table->free_value_func != NULL &&
        slot->value != value)
    {
        table->free_value_func(slot->value);
    }

    slot->key   = key;
    slot->value = value;
}

/**
 * @brief Записывает новый элемент в свободную или ранее удалённую ячейку
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     ind   Индекс целевой ячейки
 * @param[in]     key   Указатель на ключ
 * @param[in]     value Указатель на значение
 */
static void writeNewDoubleSlot(ht_double_t *table,
                               size_t       ind,
                               const void  *key,
                               void        *value)
{
    if (table->slots[ind].state == HT_DOUBLE_SLOT_DELETED)
        table->deleted_count--;

    table->slots[ind].key   = key;
    table->slots[ind].value = value;
    table->slots[ind].state = HT_DOUBLE_SLOT_OCCUPIED;
    table->size++;
}

/**
 * @brief Переносит одну активную ячейку в новую таблицу при рехешировании
 *
 * @param[in,out] new_table Временная структура с новым массивом ячеек
 * @param[in]     slot      Исходная ячейка из старого массива
 */
static void placeRehashedSlot(ht_double_t            *new_table,
                              const ht_double_slot_t *slot)
{
    size_t ind    = 0;
    bool has_slot = false;

    if (slot->state == HT_DOUBLE_SLOT_OCCUPIED)
    {
        has_slot = findFreeDoubleSlot(new_table,
                                    new_table->hash_func(slot->key),
                                    new_table->step_hash_func(slot->key),
                                    &ind);
    }

    if (has_slot)
    {
        new_table->slots[ind].key   = slot->key;
        new_table->slots[ind].value = slot->value;
        new_table->slots[ind].state = HT_DOUBLE_SLOT_OCCUPIED;
        new_table->size++;
    }
}

/**
 * @brief Перестраивает таблицу с новым размером массива, очищая tombstones
 *
 * @param[in,out] table   Указатель на хеш-таблицу
 * @param[in]     new_cap Новая ёмкость (степень двойки)
 * @return Код результата операции
 */
static ht_status_t rehashDoubleTable(ht_double_t *table,
                                     size_t       new_cap)
{
    ht_status_t status = HT_OK;

    ht_double_slot_t *new_slots = NULL;
    ht_double_t temp_table      = *table;

    if (new_cap < table->cap ||
        new_cap == 0)
    {
        status = HT_ERR_INVALID_ARG;
    }

    if (status == HT_OK)
        new_slots = calloc(new_cap,
                           sizeof(ht_double_slot_t));

    if (status == HT_OK &&
        new_slots == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        temp_table.slots         = new_slots;
        temp_table.cap           = new_cap;
        temp_table.size          = 0;
        temp_table.deleted_count = 0;

        for (size_t ind_slot = 0;
                    ind_slot < table->cap;
                    ind_slot++)
        {
            placeRehashedSlot(&temp_table,
                              &table->slots[ind_slot]);
        }

        free(table->slots);
        table->slots         = temp_table.slots;
        table->cap           = temp_table.cap;
        table->size          = temp_table.size;
        table->deleted_count = 0;
    }

    return status;
}

/**
 * @brief Проверяет заполненность таблицы и при необходимости запускает рехеширование
 *
 * Если порог превышен только из-за удалённых ячеек (tombstones), таблица
 * перестраивается с прежней ёмкостью; если из-за активных элементов — ёмкость удваивается
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @return Код результата операции
 */
static ht_status_t ensureDoubleCap(ht_double_t *table)
{
    ht_status_t status = HT_OK;

    double next_used_load = (double)(table->size + table->deleted_count + 1)
                            / (double)table->cap;

    double next_active_load = (double)(table->size + 1)
                              / (double)table->cap;

    bool need_rehash = (next_used_load > table->max_load_factor);
    bool need_grow   = (next_active_load > table->max_load_factor);
    size_t new_cap   = table->cap;

    if (need_grow &&
        table->cap > SIZE_MAX / 4)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK && need_grow)
        new_cap = table->cap * 2;

    if (status == HT_OK && need_rehash)
        status = rehashDoubleTable(table, new_cap);

    return status;
}

/**
 * @brief Добавляет в таблицу гарантированно отсутствующий в ней ключ
 *
 * @param[in,out] table     Указатель на хеш-таблицу
 * @param[in]     key       Указатель на ключ
 * @param[in]     value     Указатель на значение
 * @param[in]     key_hash  Предвычисленный хеш основной хеш-функции
 * @param[in]     step_hash Предвычисленный хеш второй хеш-функции
 * @return Код результата операции
 */
static ht_status_t insertNewDoubleEntry(ht_double_t *table,
                                        const void  *key,
                                        void        *value,
                                        size_t       key_hash,
                                        size_t       step_hash)
{
    ht_status_t status = ensureDoubleCap(table);
    size_t ind_slot    = 0;
    bool has_slot      = false;

    if (status == HT_OK)
        has_slot = findFreeDoubleSlot(table,
                                      key_hash,
                                      step_hash,
                                      &ind_slot);

    if (status == HT_OK && !has_slot)
        status = HT_ERR_FULL;

    if (status == HT_OK)
        writeNewDoubleSlot(table,
                           ind_slot,
                           key,
                           value);

    return status;
}


ht_status_t initDoubleTable(ht_double_t      **out_table,
                            const ht_config_t *config)
{
    ht_status_t status = HT_OK;

    ht_double_t *table = NULL;
    size_t cap         = 0;

    if (out_table != NULL)
        *out_table = NULL;

    if (out_table == NULL ||
        config    == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK &&
        (config->initial_capacity == 0 ||
         !(config->max_load_factor > 0.0 && config->max_load_factor < 1.0) ||
         config->hash_func == NULL ||
         config->step_hash_func == NULL ||
         config->cmp_func == NULL))
    {
        status = HT_ERR_INVALID_ARG;
    }

    if (status == HT_OK)
        cap = computePowerOfTwoCap(config->initial_capacity);

    if (status == HT_OK &&
        cap == 0)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
        table = calloc(1, sizeof(ht_double_t));

    if (status == HT_OK &&
        table == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
        table->slots = calloc(cap,
                              sizeof(ht_double_slot_t));

    if (status == HT_OK &&
        table->slots == NULL)
    {
        free(table);
        table  = NULL;
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        table->cap             = cap;
        table->size            = 0;
        table->deleted_count   = 0;
        table->max_load_factor = config->max_load_factor;
        table->hash_func       = config->hash_func;
        table->step_hash_func  = config->step_hash_func;
        table->cmp_func        = config->cmp_func;
        table->free_key_func   = config->free_key_func;
        table->free_value_func = config->free_value_func;
        *out_table             = table;
    }

    return status;
}


ht_status_t insertDoubleTable(ht_double_t *table,
                              const void  *key,
                              void        *value)
{
    ht_status_t status = HT_OK;

    size_t existing_ind = 0;
    bool   exists       = false;

    size_t key_hash  = 0,
           step_hash = 0;

    if (table == NULL ||
        key   == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        key_hash  = table->hash_func(key);
        step_hash = table->step_hash_func(key);
        exists    = findDoubleSlotInd(table,
                                      key,
                                      key_hash,
                                      step_hash,
                                      &existing_ind);
    }

    if (status == HT_OK && exists)
        updateDoubleSlot(table,
                         &table->slots[existing_ind],
                         key,
                         value);

    if (status == HT_OK && !exists)
        status = insertNewDoubleEntry(table,
                                      key,
                                      value,
                                      key_hash,
                                      step_hash);

    return status;
}


ht_status_t findDoubleTable(const ht_double_t *table,
                            const void        *key,
                            void             **out_value)
{
    ht_status_t status = HT_OK;

    size_t ind_slot = 0;
    bool found      = false;

    if (table     == NULL ||
        key       == NULL ||
        out_value == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        *out_value = NULL;
        found      = findDoubleSlotInd(table,
                                       key,
                                       table->hash_func(key),
                                       table->step_hash_func(key),
                                       &ind_slot);
    }

    if (status == HT_OK && !found)
        status = HT_ERR_KEY_NOT_FOUND;

    if (status == HT_OK)
        *out_value = table->slots[ind_slot].value;

    return status;
}


ht_status_t removeDoubleTable(ht_double_t *table,
                              const void  *key)
{
    ht_status_t status = HT_OK;

    size_t ind_slot = 0;
    bool found      = false;

    if (table == NULL ||
        key   == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
        found = findDoubleSlotInd(table,
                                  key,
                                  table->hash_func(key),
                                  table->step_hash_func(key),
                                  &ind_slot);

    if (status == HT_OK && !found)
        status = HT_ERR_KEY_NOT_FOUND;

    if (status == HT_OK)
    {
        freeDoubleSlotData(table, &table->slots[ind_slot]);
        table->slots[ind_slot].key   = NULL;
        table->slots[ind_slot].value = NULL;
        table->slots[ind_slot].state = HT_DOUBLE_SLOT_DELETED;
        table->size--;
        table->deleted_count++;
    }

    return status;
}


ht_status_t destroyDoubleTable(ht_double_t **table)
{
    ht_status_t status = HT_OK;

    ht_double_t *del_table = NULL;

    if (table == NULL)
        status = HT_ERR_NULL_PTR;

    if (status == HT_OK && *table != NULL)
    {
        del_table = *table;

        for (size_t ind_slot = 0;
                    ind_slot < del_table->cap;
                    ind_slot++)
        {
            freeDoubleSlot(del_table,
                           &del_table->slots[ind_slot]);
        }

        free(del_table->slots);
        free(del_table);
        *table = NULL;
    }

    return status;
}