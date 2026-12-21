/**
 * @file ht_bounded_rh.c
 * @brief Реализация хеш-таблицы c модифицированным методом Робин Гуда с ограниченным
 *        смещением и буфером переполнения
 */

#include "../include/methods/ht_bounded_rh.h"

#include <stdint.h>
#include <stdlib.h>

/**
 * @brief Обменивает содержимое двух ячеек таблицы
 *
 * @param[in,out] first_slot  Первая ячейка
 * @param[in,out] second_slot Вторая ячейка
 */
static void swapBrhSlots(ht_brh_slot_t *first_slot,
                         ht_brh_slot_t *second_slot)
{
    ht_brh_slot_t temp = *first_slot;
    *first_slot        = *second_slot;
    *second_slot       = temp;
}

/**
 * @brief Сбрасывает поля ячейки в пустое состояние
 *
 * @param[out] slot Очищаемая ячейка
 */
static void clearBrhSlot(ht_brh_slot_t *slot)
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
static void freeBrhSlotData(const ht_bounded_rh_t *table,
                            ht_brh_slot_t         *slot)
{
    if (table->free_key_func != NULL)
        table->free_key_func((void *)slot->key);

    if (table->free_value_func != NULL)
        table->free_value_func(slot->value);
}

/**
 * @brief Освобождает данные ячейки основной таблицы, если она занята
 *
 * @param[in]     table Указатель на хеш-таблицу
 * @param[in,out] slot  Проверяемая ячейка
 */
static void freeMainBrhSlot(const ht_bounded_rh_t *table,
                            ht_brh_slot_t         *slot)
{
    if (slot->is_occupied)
        freeBrhSlotData(table, slot);
}

/**
 * @brief Обновляет ключ и значение в уже существующей ячейке
 *
 * @param[in]     table Указатель на хеш-таблицу
 * @param[in,out] slot  Обновляемая ячейка
 * @param[in]     key   Новый указатель на ключ
 * @param[in]     value Новый указатель на значение
 */
static void updateBrhSlot(const ht_bounded_rh_t *table,
                          ht_brh_slot_t         *slot,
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
 * @brief Ищет индекс ключа в окне основной таблицы длиной не более d_max + 1
 *
 * Выполняет раннюю остановку при встрече пустой ячейки или элемента
 * со смещением строго меньше текущего номера шага
 *
 * @param[in]  table    Указатель на хеш-таблицу
 * @param[in]  key      Искомый ключ
 * @param[in]  key_hash Предвычисленный хеш ключа
 * @param[out] out_ind  Индекс найденной ячейки (записывается при успехе)
 * @return true, если ключ найден в основной таблице, иначе false
 */
static bool findBrhMainInd(const ht_bounded_rh_t *table,
                           const void            *key,
                           size_t                 key_hash,
                           size_t                *out_ind)
{
    size_t ind = key_hash % table->cap;

    size_t step  = 0;
    bool found   = false;
    bool stopped = false;

    while (step <= table->max_probe_dist &&
           step < table->cap &&
           !found &&
           !stopped)
    {
        stopped = !(table->slots[ind].is_occupied) ||
                   (table->slots[ind].probe_dist < step);

        found = !stopped &&
                (table->cmp_func(table->slots[ind].key, key) == 0);

        if (!found && !stopped)
        {
            ind = (ind + 1) % table->cap;
            step++;
        }
    }

    if (found)
        *out_ind = ind;

    return found;
}

/**
 * @brief Выполняет линейный поиск ключа в буфере переполнения
 *
 * @param[in]  table   Указатель на хеш-таблицу
 * @param[in]  key     Искомый ключ
 * @param[out] out_ind Индекс найденной ячейки в буфере (записывается при успехе)
 * @return true, если ключ найден в буфере переполнения, иначе false
 */
static bool findBrhOverflowInd(const ht_bounded_rh_t *table,
                               const void            *key,
                               size_t                *out_ind)
{
    size_t ind = 0;
    bool found = false;

    while (ind < table->over_slots_size &&
           !found)
    {
        found = (table->cmp_func(table->overflow_slots[ind].key, key)
                 == 0);

        if (!found)
            ind++;
    }

    if (found)
        *out_ind = ind;

    return found;
}

/**
 * @brief Ищет указатель на ячейку с заданным ключом в обеих частях таблицы
 *
 * @param[in] table    Указатель на хеш-таблицу
 * @param[in] key      Искомый ключ
 * @param[in] key_hash Предвычисленный хеш ключа
 * @return Указатель на найденную ячейку или NULL, если ключ отсутствует
 */
static ht_brh_slot_t* findBrhSlot(const ht_bounded_rh_t *table,
                                  const void            *key,
                                  size_t                 key_hash)
{
    ht_brh_slot_t* result = NULL;
    size_t         ind    = 0;

    if (findBrhMainInd(table, key, key_hash, &ind))
        result = &table->slots[ind];

    if (result == NULL &&
        findBrhOverflowInd(table, key, &ind))
    {
        result = &table->overflow_slots[ind];
    }

    return result;
}

/**
 * @brief Динамически удваивает выделенную память под буфер переполнения
 *
 * Используется в вырожденном случае, когда перехеширование не устраняет
 * коллизии и буферу требуется дополнительная ёмкость
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @return Код результата операции
 */
static ht_status_t growBrhOverflow(ht_bounded_rh_t *table)
{
    ht_status_t status = HT_OK;

    size_t         new_cap = 0;
    ht_brh_slot_t *new_buf = NULL;

    if (table->over_slots_cap > SIZE_MAX / 2)
        status = HT_ERR_ALLOC;

    if (status == HT_OK)
    {
        new_cap = (table->over_slots_cap == 0)
                  ? 1
                  : table->over_slots_cap * 2;

        new_buf = realloc(table->overflow_slots,
                          new_cap * sizeof(ht_brh_slot_t));
    }

    if (status == HT_OK &&
        new_buf == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        table->overflow_slots = new_buf;
        table->over_slots_cap = new_cap;
    }

    return status;
}

/**
 * @brief Добавляет вытесненный элемент в конец буфера переполнения
 *
 * @param[in,out] table      Указатель на хеш-таблицу
 * @param[in]     entry_elem Переносимый элемент
 * @return Код результата операции
 */
static ht_status_t appendBrhOverflow(ht_bounded_rh_t *table,
                                     ht_brh_slot_t    entry_elem)
{
    ht_status_t status = HT_OK;

    if (table->over_slots_size >= table->over_slots_cap)
        status = growBrhOverflow(table);

    if (status == HT_OK)
    {
        entry_elem.probe_dist  = 0;
        entry_elem.is_occupied = true;

        table->overflow_slots[table->over_slots_size] = entry_elem;
        table->over_slots_size++;
    }

    return status;
}

/**
 * @brief Выполняет один шаг вытеснения по правилу Робин Гуда и сдвигает индекс
 *
 * @param[in,out] table    Указатель на хеш-таблицу
 * @param[in,out] incoming Переносимый элемент
 * @param[in,out] ind      Текущий индекс в основной таблице
 */
static void stepBrhProbe(ht_bounded_rh_t *table,
                         ht_brh_slot_t   *incoming,
                         size_t          *ind)
{
    if (table->slots[*ind].probe_dist <
        incoming->probe_dist)
    {
        swapBrhSlots(&table->slots[*ind],
                     incoming);
    }

    *ind = (*ind + 1) % table->cap;
    incoming->probe_dist++;
}

/**
 * @brief Размещает новый элемент в основной таблице или буфере
 *
 * Цикл пробирования строго ограничен d_max + 1 шагами (step от 0 до d_max)
 * Если свободная ячейка не найдена, оставшийся элемент отправляется в буфер переполнения
 *
 * @param[in,out] table    Указатель на хеш-таблицу
 * @param[in]     key      Указатель на ключ
 * @param[in]     value    Указатель на значение
 * @param[in]     key_hash Предвычисленный хеш ключа
 * @return Код результата операции
 */
static ht_status_t insertNewBrhEntry(ht_bounded_rh_t *table,
                                     const void      *key,
                                     void            *value,
                                     size_t           key_hash)
{
    ht_status_t status = HT_OK;

    ht_brh_slot_t incoming = {
        .key         = key,
        .value       = value,
        .probe_dist  = 0,
        .is_occupied = true
    };

    size_t ind  = key_hash % table->cap;
    size_t step = 0;
    bool placed = false;

    while (step <= table->max_probe_dist &&
           step < table->cap &&
           !placed)
    {
        if (!table->slots[ind].is_occupied)
        {
            table->slots[ind] = incoming;
            table->main_size++;
            placed = true;
        }

        if (!placed)
        {
            stepBrhProbe(table, &incoming, &ind);
            step++;
        }
    }

    if (!placed)
        status = appendBrhOverflow(table, incoming);

    return status;
}

/**
 * @brief Переносит все активные записи основной таблицы в новую временную таблицу
 *
 * @param[in,out] new_table Временная таблица с новым массивом
 * @param[in]     table     Исходная таблица
 * @return Код результата операции
 */
static ht_status_t rehashBrhMainSlots(ht_bounded_rh_t       *new_table,
                                      const ht_bounded_rh_t *table)
{
    ht_status_t status = HT_OK;

    for (size_t ind_slot = 0;
                ind_slot < table->cap &&
                status == HT_OK;
                ind_slot++)
    {
        if (table->slots[ind_slot].is_occupied)
            status = insertNewBrhEntry(new_table,
                                       table->slots[ind_slot].key,
                                       table->slots[ind_slot].value,
                                       new_table->hash_func(table->slots[ind_slot].key));
    }

    return status;
}

/**
 * @brief Переносит все записи буфера переполнения в новую временную таблицу
 *
 * @param[in,out] new_table Временная таблица с новым массивом
 * @param[in]     table     Исходная таблица
 * @return Код результата операции
 */
static ht_status_t rehashBrhOverflowSlots(ht_bounded_rh_t       *new_table,
                                          const ht_bounded_rh_t *table)
{
    ht_status_t status = HT_OK;

    for (size_t ind_over_slot = 0;
                ind_over_slot < table->over_slots_size &&
                status == HT_OK;
                ind_over_slot++)
    {
        status = insertNewBrhEntry(new_table,
                                   table->overflow_slots[ind_over_slot].key,
                                   table->overflow_slots[ind_over_slot].value,
                                   new_table->hash_func(table->overflow_slots[ind_over_slot].key));
    }

    return status;
}

/**
 * @brief Перестраивает основную таблицу и буфер переполнения с новой ёмкостью
 *
 * @param[in,out] table   Указатель на хеш-таблицу
 * @param[in]     new_cap Новая ёмкость основной таблицы
 * @return Код результата операции
 */
static ht_status_t rehashBrhTable(ht_bounded_rh_t *table,
                                  size_t           new_cap)
{
    ht_status_t status = HT_OK;

    ht_brh_slot_t  *new_slots    = NULL;
    ht_brh_slot_t  *new_overflow = NULL;
    ht_bounded_rh_t temp_table   = *table;
    bool            temp_ready   = false;

    if (new_cap <= table->cap)
        status = HT_ERR_INVALID_ARG;

    if (status == HT_OK)
        new_slots = calloc(new_cap,
                           sizeof(ht_brh_slot_t));

    if (status == HT_OK &&
        new_slots == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
        new_overflow = calloc(table->over_slots_threshold,
                              sizeof(ht_brh_slot_t));

    if (status == HT_OK &&
        new_overflow == NULL)
    {
        free(new_slots);
        new_slots = NULL;
        status    = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        temp_table.slots           = new_slots;
        temp_table.cap             = new_cap;
        temp_table.main_size       = 0;
        temp_table.overflow_slots  = new_overflow;
        temp_table.over_slots_size = 0;
        temp_table.over_slots_cap  = table->over_slots_threshold;
        temp_ready                 = true;

        status = rehashBrhMainSlots(&temp_table, table);
    }

    if (status == HT_OK)
        status = rehashBrhOverflowSlots(&temp_table, table);

    if (temp_ready && status == HT_OK)
    {
        free(table->slots);
        free(table->overflow_slots);
        *table = temp_table;
    }

    if (temp_ready && status != HT_OK)
    {
        free(temp_table.slots);
        free(temp_table.overflow_slots);
    }

    return status;
}

/**
 * @brief Проверяет двойной критерий перехеширования (по alpha_max и C_пер)
 *
 * При необходимости расширяет таблицу и гарантирует наличие свободного места
 * в буфере переполнения до начала каскада вытеснений
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @return Код результата операции
 */
static ht_status_t ensureBrhCap(ht_bounded_rh_t *table)
{
    ht_status_t status = HT_OK;

    bool alpha_exceeded = ((double)(table->main_size + 1)
                           / (double)table->cap
                           > table->max_load_factor);

    bool overflow_full = (table->over_slots_size
                          >= table->over_slots_cap);

    bool need_rehash = alpha_exceeded ||
                       overflow_full;

    size_t new_cap = table->cap;

    if (need_rehash &&
        new_cap > SIZE_MAX / 2)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK && need_rehash)
        new_cap *= 2;

    while (status == HT_OK &&
           need_rehash &&
           (double)(table->main_size + 1)
           / (double)new_cap
           > table->max_load_factor)
    {
        if (new_cap > SIZE_MAX / 2)
            status = HT_ERR_ALLOC;

        if (status == HT_OK)
            new_cap *= 2;
    }

    if (status == HT_OK && need_rehash)
        status = rehashBrhTable(table, new_cap);

    if (status == HT_OK &&
        table->over_slots_size >= table->over_slots_cap)
    {
        status = growBrhOverflow(table);
    }

    return status;
}


/**
 * @brief Выполняет обратный сдвиг после удаления из основной таблицы
 *
 * @param[in,out] table     Указатель на хеш-таблицу
 * @param[in]     start_ind Индекс удалённой ячейки
 */
static void shiftBackwardBrhSlots(ht_bounded_rh_t *table,
                                  size_t           start_ind)
{
    size_t curr_ind = start_ind;
    size_t next_ind = (curr_ind + 1) % table->cap;

    while (next_ind != start_ind &&
           table->slots[next_ind].is_occupied &&
           table->slots[next_ind].probe_dist > 0)
    {
        table->slots[curr_ind] = table->slots[next_ind];
        table->slots[curr_ind].probe_dist--;

        curr_ind = next_ind;
        next_ind = (curr_ind + 1) % table->cap;
    }

    clearBrhSlot(&table->slots[curr_ind]);
}

/**
 * @brief Удаляет элемент из буфера переполнения заменой на последний
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     ind   Индекс удаляемого элемента в буфере
 */
static void removeBrhOverflowAt(ht_bounded_rh_t *table,
                                size_t           ind)
{
    size_t last_ind = table->over_slots_size - 1;

    freeBrhSlotData(table, &table->overflow_slots[ind]);

    if (ind != last_ind)
        table->overflow_slots[ind] = table->overflow_slots[last_ind];

    clearBrhSlot(&table->overflow_slots[last_ind]);
    table->over_slots_size--;
}


ht_status_t initBoundedRhTable(ht_bounded_rh_t   **out_table,
                               const ht_config_t  *config)
{
    ht_status_t status = HT_OK;

    ht_bounded_rh_t *table = NULL;

    size_t max_probe_dist = HT_BRH_DEFAULT_MAX_DIB;
    size_t overflow_cap   = HT_BRH_DEFAULT_OVERFLOW_CAP;

    if (out_table != NULL)
        *out_table = NULL;

    if (out_table == NULL ||
        config    == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK &&
        (config->initial_capacity == 0 ||
         !(config->max_load_factor > 0.0 &&
           config->max_load_factor < 1.0) ||
         config->max_probe_dist >= UINT32_MAX ||
         config->hash_func == NULL ||
         config->cmp_func == NULL))
    {
        status = HT_ERR_INVALID_ARG;
    }

    if (status == HT_OK &&
        config->max_probe_dist > 0)
    {
        max_probe_dist = config->max_probe_dist;
    }

    if (status == HT_OK &&
        config->overflow_capacity > 0)
    {
        overflow_cap = config->overflow_capacity;
    }

    if (status == HT_OK)
        table = calloc(1, sizeof(ht_bounded_rh_t));

    if (status == HT_OK &&
        table == NULL)
    {
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
        table->slots = calloc(config->initial_capacity,
                              sizeof(ht_brh_slot_t));

    if (status == HT_OK &&
        table->slots == NULL)
    {
        free(table);
        table  = NULL;
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
        table->overflow_slots = calloc(overflow_cap,
                                       sizeof(ht_brh_slot_t));

    if (status == HT_OK &&
        table->overflow_slots == NULL)
    {
        free(table->slots);
        free(table);
        table  = NULL;
        status = HT_ERR_ALLOC;
    }

    if (status == HT_OK)
    {
        table->cap                  = config->initial_capacity;
        table->main_size            = 0;
        table->over_slots_size      = 0;
        table->over_slots_cap       = overflow_cap;
        table->over_slots_threshold = overflow_cap;
        table->max_probe_dist       = max_probe_dist;
        table->max_load_factor      = config->max_load_factor;
        table->hash_func            = config->hash_func;
        table->cmp_func             = config->cmp_func;
        table->free_key_func        = config->free_key_func;
        table->free_value_func      = config->free_value_func;
        *out_table                  = table;
    }

    return status;
}


ht_status_t insertBoundedRhTable(ht_bounded_rh_t *table,
                                 const void      *key,
                                 void            *value)
{
    ht_status_t status = HT_OK;

    ht_brh_slot_t *existing_slot = NULL;
    size_t         key_hash      = 0;

    if (table == NULL ||
        key   == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        key_hash      = table->hash_func(key);
        existing_slot = findBrhSlot(table, key, key_hash);
    }

    if (status == HT_OK &&
        existing_slot != NULL)
    {
        updateBrhSlot(table, existing_slot, key, value);
    }

    if (status == HT_OK &&
        existing_slot == NULL)
    {
        status = ensureBrhCap(table);

        if (status == HT_OK)
            status = insertNewBrhEntry(table, key, value, key_hash);
    }

    return status;
}


ht_status_t findBoundedRhTable(const ht_bounded_rh_t *table,
                               const void            *key,
                               void                 **out_value)
{
    ht_status_t status = HT_OK;

    ht_brh_slot_t* found_slot = NULL;

    if (table     == NULL ||
        key       == NULL ||
        out_value == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
    {
        *out_value = NULL;
        found_slot = findBrhSlot(table,
                                 key,
                                 table->hash_func(key));
    }

    if (status == HT_OK &&
        found_slot == NULL)
    {
        status = HT_ERR_KEY_NOT_FOUND;
    }

    if (status == HT_OK)
        *out_value = found_slot->value;

    return status;
}


ht_status_t removeBoundedRhTable(ht_bounded_rh_t *table,
                                 const void      *key)
{
    ht_status_t status = HT_OK;

    size_t ind_slot    = 0;
    bool   in_main     = false;
    bool   in_overflow = false;

    if (table == NULL ||
        key   == NULL)
    {
        status = HT_ERR_NULL_PTR;
    }

    if (status == HT_OK)
        in_main = findBrhMainInd(table,
                                 key,
                                 table->hash_func(key),
                                 &ind_slot);

    if (status == HT_OK && in_main)
    {
        freeBrhSlotData(table, &table->slots[ind_slot]);
        shiftBackwardBrhSlots(table, ind_slot);
        table->main_size--;
    }

    if (status == HT_OK && !in_main)
        in_overflow = findBrhOverflowInd(table, key, &ind_slot);

    if (status == HT_OK &&
        !in_main &&
        in_overflow)
    {
        removeBrhOverflowAt(table, ind_slot);
    }

    if (status == HT_OK &&
        !in_main &&
        !in_overflow)
    {
        status = HT_ERR_KEY_NOT_FOUND;
    }

    return status;
}


ht_status_t destroyBoundedRhTable(ht_bounded_rh_t **table)
{
    ht_status_t status = HT_OK;

    ht_bounded_rh_t *del_table = NULL;

    if (table == NULL)
        status = HT_ERR_NULL_PTR;

    if (status == HT_OK && *table != NULL)
    {
        del_table = *table;

        for (size_t ind_slot = 0;
                    ind_slot < del_table->cap;
                    ind_slot++)
        {
            freeMainBrhSlot(del_table,
                            &del_table->slots[ind_slot]);
        }

        for (size_t ind_over_slot = 0;
                    ind_over_slot < del_table->over_slots_size;
                    ind_over_slot++)
        {
            freeBrhSlotData(del_table,
                            &del_table->overflow_slots[ind_over_slot]);
        }

        free(del_table->slots);
        free(del_table->overflow_slots);
        free(del_table);
        *table = NULL;
    }

    return status;
}