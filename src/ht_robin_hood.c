/**
 * @file ht_robin_hood.c
 * @brief Реализация хеш-таблицы с разрешением коллизий методом Робин Гуда
 */

#include "../include/methods/ht_robin_hood.h"

#include <stdint.h>
#include <stdlib.h>

/**
 * @brief Обменивает содержимое двух ячеек таблицы
 *
 * @param[in,out] first_slot  Первая ячейка
 * @param[in,out] second_slot Вторая ячейка
 */
static void swapRhSlots(ht_rh_slot_t *first_slot,
                        ht_rh_slot_t *second_slot)
{
    ht_rh_slot_t temp = *first_slot;
    *first_slot       = *second_slot;
    *second_slot      = temp;
}

/**
 * @brief Сбрасывает поля ячейки в пустое состояние
 *
 * @param[out] slot Очищаемая ячейка
 */
static void clearRhSlot(ht_rh_slot_t *slot)
{
    slot->key         = NULL;
    slot->value       = NULL;
    slot->probe_dist  = 0;
    slot->is_occupied = false;
}

/**
 * @brief Вызывает пользовательские деструкторы для ключа и значения ячейки
 *
 * @param[in]     table Указатель на хеш-таблицу
 * @param[in,out] slot  Ячейка, данные которой освобождаются
 */
static void freeRhSlotData(const ht_robin_hood_t *table,
                           ht_rh_slot_t          *slot)
{
    if (table->free_key_func != NULL)
        table->free_key_func((void *)slot->key);

    if (table->free_value_func != NULL)
        table->free_value_func(slot->value);
}

/**
 * @brief Освобождает данные ячейки, если она занята
 *
 * @param[in]     table Указатель на хеш-таблицу
 * @param[in,out] slot  Проверяемая ячейка
 */
static void freeRhSlot(const ht_robin_hood_t *table,
                       ht_rh_slot_t          *slot)
{
    if (slot->is_occupied)
        freeRhSlotData(table, slot);
}

/**
 * @brief Обновляет ключ и значение в уже занятой ячейке
 *
 * @param[in]     table Указатель на хеш-таблицу
 * @param[in,out] slot  Обновляемая ячейка
 * @param[in]     key   Новый указатель на ключ
 * @param[in]     value Новый указатель на значение
 */
static void updateRhSlot(const ht_robin_hood_t *table,
                         ht_rh_slot_t          *slot,
                         const void            *key,
                         void                  *value)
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
 * @brief Ищет индекс ячейки с заданным ключом с ранней остановкой по PSL
 *
 * Поиск прекращается сразу, как только встречается пустая ячейка или элемент,
 * чьё расстояние пробирования меньше текущего пройденного расстояния
 *
 * @param[in]  table   Указатель на хеш-таблицу
 * @param[in]  key     Искомый ключ
 * @param[out] out_ind Индекс найденной ячейки (записывается при успехе)
 * @return true, если ключ найден, иначе false
 */
static bool findRhSlotInd(const ht_robin_hood_t *table,
                          const void            *key,
                          size_t                 key_hash,
                          size_t                *out_ind)
{
    size_t ind = key_hash % table->cap;

    size_t probe_dist = 0;
    bool found        = false;
    bool stopped      = false;

    while (probe_dist < table->cap &&
           !found &&
           !stopped)
    {
        stopped = !(table->slots[ind].is_occupied) ||
                   (table->slots[ind].probe_dist < probe_dist);

        found = !stopped &&
                (table->cmp_func(table->slots[ind].key, key) == 0);

        if (!found && !stopped)
        {
            ind = (ind + 1) % table->cap;
            probe_dist++;
        }
    }

    if (found)
        *out_ind = ind;

    return found;
}

/**
 * @brief Помещает новый элемент в таблицу по правилу Робин Гуда
 *
 * Если на пути встречается элемент с меньшим PSL, чем у вставляемого,
 * элементы меняются местами, и дальнейший сдвиг продолжается для вытесненного
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на ключ
 * @param[in]     value Указатель на значение
 * @return true, если элемент успешно размещён, иначе false (таблица заполнена)
 */
static bool placeNewRhEntry(ht_robin_hood_t *table,
                            const void      *key,
                            void            *value,
                            size_t           key_hash)
{
    ht_rh_slot_t incoming = {
        .key         = key,
        .value       = value,
        .probe_dist  = 0,
        .is_occupied = true
    };

    size_t ind = key_hash % table->cap;

    size_t steps = 0;
    bool placed  = false;

    while (steps < table->cap &&
           !placed)
    {
        if (!table->slots[ind].is_occupied)
        {
            table->slots[ind] = incoming;
            table->size++;
            placed = true;
        }

        if (!placed &&
            table->slots[ind].probe_dist < incoming.probe_dist)
        {
            swapRhSlots(&table->slots[ind], &incoming);
        }

        if (!placed)
        {
            ind = (ind + 1) % table->cap;
            incoming.probe_dist++;
            steps++;
        }
    }

    return placed;
}

/**
 * @brief Переносит одну занятую ячейку в новую таблицу при рехешировании
 *
 * @param[in,out] new_table Временная структура с новым массивом ячеек
 * @param[in]     slot      Исходная ячейка из старого массива
 */
static void placeRehashedRhSlot(ht_robin_hood_t    *new_table,
                                const ht_rh_slot_t *slot)
{
    if (slot->is_occupied)
        placeNewRhEntry(new_table,
                        slot->key,
                        slot->value,
                        new_table->hash_func(slot->key));
}

/**
 * @brief Перестраивает таблицу с новым размером массива ячеек
 *
 * @param[in,out] table   Указатель на хеш-таблицу
 * @param[in]     new_cap Новая ёмкость таблицы
 * @return Код результата операции
 */
static ht_status_t rehashRhTable(ht_robin_hood_t *table,
                                 size_t           new_cap)
{
    ht_status_t status = HT_OK;

    ht_rh_slot_t *new_slots    = NULL;
    ht_robin_hood_t temp_table = *table;

    if (new_cap <= table->cap)
        status = HT_ERR_INVALID_ARG;

    if (status == HT_OK)
        new_slots = calloc(new_cap,
                           sizeof(ht_rh_slot_t));

    if (status == HT_OK &&
        new_slots == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        temp_table.slots = new_slots;
        temp_table.cap   = new_cap;
        temp_table.size  = 0;

        for (size_t ind_slot = 0;
                    ind_slot < table->cap;
                    ind_slot++)
        {
            placeRehashedRhSlot(&temp_table,
                                &table->slots[ind_slot]);
        }

        free(table->slots);
        table->slots = temp_table.slots;
        table->cap   = temp_table.cap;
        table->size  = temp_table.size;
    }

    return status;
}

/**
 * @brief Проверяет коэффициент заполнения и при необходимости расширяет таблицу
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @return Код результата операции
 */
static ht_status_t ensureRhCap(ht_robin_hood_t *table)
{
    ht_status_t status = HT_OK;

    size_t new_cap   = table->cap;
    bool need_rehash = false;

    while (status == HT_OK &&
           (double)(table->size + 1)
           / (double)new_cap
           > table->max_load_factor)
    {
        need_rehash = true;

        if (new_cap > SIZE_MAX / 2)
            status = HT_ERR_ALLOC;

        if (status == HT_OK)
            new_cap *= 2;
    }

    if (status == HT_OK && need_rehash)
        status = rehashRhTable(table, new_cap);

    return status;
}

/**
 * @brief Добавляет в таблицу гарантированно отсутствующий ключ
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на ключ
 * @param[in]     value Указатель на значение
 * @return Код результата операции
 */
static ht_status_t insertNewRhEntry(ht_robin_hood_t *table,
                                    const void      *key,
                                    void            *value,
                                    size_t           key_hash)
{
    ht_status_t status = ensureRhCap(table);
    bool placed        = false;

    if (status == HT_OK)
        placed = placeNewRhEntry(table, key, value, key_hash);

    if (status == HT_OK && !placed)
        status = HT_ERR_FULL;

    return status;
}

/**
 * @brief Выполняет обратный сдвиг (backward shift) после удаления элемента
 *
 * Сдвигает следующие элементы с ненулевым PSL на одну позицию назад,
 * уменьшая их probe_dist, пока не встретится пустая ячейка или элемент
 * на своей идеальной позиции (probe_dist == 0)
 *
 * @param[in,out] table     Указатель на хеш-таблицу
 * @param[in]     start_ind Индекс удалённой ячейки
 */
static void shiftBackwardRhSlots(ht_robin_hood_t *table,
                                 size_t           start_ind)
{
    size_t curr_ind = start_ind;
    size_t next_ind = (curr_ind + 1) % table->cap;

    clearRhSlot(&table->slots[curr_ind]);

    while (next_ind != start_ind &&
           table->slots[next_ind].is_occupied &&
           table->slots[next_ind].probe_dist > 0)
    {
        table->slots[curr_ind] = table->slots[next_ind];
        table->slots[curr_ind].probe_dist--;
        clearRhSlot(&table->slots[next_ind]);

        curr_ind = next_ind;
        next_ind = (curr_ind + 1) % table->cap;
    }
}


ht_status_t initRobinHoodTable(ht_robin_hood_t  **out_table,
                               const ht_config_t *config)
{
    ht_status_t status = HT_OK;

    ht_robin_hood_t *table = NULL;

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
         config->cmp_func == NULL))
    {
        status = HT_ERR_INVALID_ARG;
    }

    if (status == HT_OK)
        table = calloc(1, sizeof(ht_robin_hood_t));

    if (status == HT_OK &&
        table == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
        table->slots = calloc(config->initial_capacity,
                              sizeof(ht_rh_slot_t));

    if (status == HT_OK &&
        table->slots == NULL)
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


ht_status_t insertRobinHoodTable(ht_robin_hood_t *table,
                                 const void      *key,
                                 void            *value)
{
    ht_status_t status = HT_OK;

    size_t existing_ind = 0;
    bool   exists       = false;

    size_t key_hash = 0;

    if (table == NULL ||
        key   == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        key_hash = table->hash_func(key);
        
        exists = findRhSlotInd(table,
                               key,
                               key_hash,
                               &existing_ind);
    }

    if (status == HT_OK && exists)
        updateRhSlot(table,
                     &table->slots[existing_ind],
                     key,
                     value);

    if (status == HT_OK && !exists)
        status = insertNewRhEntry(table,
                                  key,
                                  value,
                                  key_hash);

    return status;
}


ht_status_t findRobinHoodTable(const ht_robin_hood_t *table,
                               const void            *key,
                               void                 **out_value)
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
        found      = findRhSlotInd(table,
                                   key,
                                   table->hash_func(key),
                                   &ind_slot);
    }

    if (status == HT_OK && !found)
        status = HT_ERR_KEY_NOT_FOUND;

    if (status == HT_OK)
        *out_value = table->slots[ind_slot].value;

    return status;
}


ht_status_t removeRobinHoodTable(ht_robin_hood_t *table,
                                 const void      *key)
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
        found = findRhSlotInd(table,
                              key,
                              table->hash_func(key),
                              &ind_slot);

    if (status == HT_OK && !found)
        status = HT_ERR_KEY_NOT_FOUND;

    if (status == HT_OK)
    {
        freeRhSlotData(table, &table->slots[ind_slot]);
        shiftBackwardRhSlots(table, ind_slot);
        table->size--;
    }

    return status;
}


ht_status_t destroyRobinHoodTable(ht_robin_hood_t **table)
{
    ht_status_t status = HT_OK;

    ht_robin_hood_t *del_table = NULL;

    if (table == NULL)
        status = HT_ERR_NULL_PTR;

    if (status == HT_OK && *table != NULL)
    {
        del_table = *table;

        for (size_t ind_slot = 0;
                    ind_slot < del_table->cap;
                    ind_slot++)
        {
            freeRhSlot(del_table,
                       &del_table->slots[ind_slot]);
        }

        free(del_table->slots);
        free(del_table);
        *table = NULL;
    }

    return status;
}