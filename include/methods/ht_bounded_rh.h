/**
 * @file ht_bounded_rh.h
 * @brief Интерфейс модифицированной хеш-таблицы: метод Робин Гуда
 *        с ограниченным смещением и буфером переполнения
 */

#ifndef HT_BOUNDED_RH_H
#define HT_BOUNDED_RH_H

#include <stdbool.h>
#include <stdint.h>
#include "../ht_types.h"

/** @brief Значение предельного смещения d_max по умолчанию */
#define HT_BRH_DEFAULT_MAX_DIB 16

/** @brief Пороговая ёмкость буфера переполнения C_пер по умолчанию */
#define HT_BRH_DEFAULT_OVERFLOW_CAP 16

/**
 * @struct ht_brh_slot_t
 * @brief Ячейка основной таблицы и буфера переполнения
 */
typedef struct {
    const void *key;         ///< Указатель на ключ
    void       *value;       ///< Указатель на значение
    uint32_t    probe_dist;  ///< Расстояние от идеального индекса
    bool        is_occupied; ///< Флаг занятости ячейки
} ht_brh_slot_t;

/**
 * @struct ht_bounded_rh_t
 * @brief Структура хеш-таблицы с ограниченным методом Робин Гуда и буфером переполнения
 */
typedef struct {
    ht_brh_slot_t *slots;                 ///< Основной массив ячеек
    size_t         cap;                   ///< Ёмкость основной таблицы (m)
    size_t         main_size;             ///< Число элементов в основной таблице

    ht_brh_slot_t *overflow_slots;        ///< Буфер переполнения
    size_t         over_slots_size;       ///< Текущее число элементов в буфере (n_пер)
    size_t         over_slots_cap;        ///< Выделенная ёмкость буфера переполнения
    size_t         over_slots_threshold;  ///< Пороговая ёмкость буфера для перехеширования (C_пер)

    size_t         max_probe_dist;        ///< Предельное допустимое смещение (d_max)
    
    double         max_load_factor;       ///< Максимальный коэффициент заполнения основной таблицы
    ht_hash_func_t hash_func;             ///< Функция хеширования ключей
    ht_cmp_func_t  cmp_func;              ///< Функция сравнения ключей
    ht_free_func_t free_key_func;         ///< Деструктор ключа (или NULL)
    ht_free_func_t free_value_func;       ///< Деструктор значения (или NULL)
} ht_bounded_rh_t;


/**
 * @brief Создаёт и инициализирует хеш-таблицу с ограниченным методом Робин Гуда
 *
 * Если config->max_probe_dist или config->overflow_capacity равны 0,
 * используются значения по умолчанию (HT_BRH_DEFAULT_MAX_DIB и HT_BRH_DEFAULT_OVERFLOW_CAP)
 *
 * @param[out] out_table Адрес указателя для сохранения созданной таблицы
 * @param[in]  config    Параметры инициализации таблицы
 * @return Код результата операции (ht_status_t)
 */
ht_status_t initBoundedRhTable(ht_bounded_rh_t   **out_table,
                               const ht_config_t  *config);

/**
 * @brief Вставляет пару ключ-значение или обновляет значение существующего ключа
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на ключ
 * @param[in]     value Указатель на значение
 * @return Код результата операции (ht_status_t)
 */
ht_status_t insertBoundedRhTable(ht_bounded_rh_t *table,
                                 const void      *key,
                                 void            *value);

/**
 * @brief Ищет значение по ключу в окне основной таблицы и буфере переполнения
 *
 * @param[in]  table     Указатель на хеш-таблицу
 * @param[in]  key       Указатель на искомый ключ
 * @param[out] out_value Адрес указателя для записи найденного значения
 * @return Код результата операции (ht_status_t)
 */
ht_status_t findBoundedRhTable(const ht_bounded_rh_t *table,
                               const void            *key,
                               void                 **out_value);

/**
 * @brief Удаляет элемент по ключу (обратный сдвиг в основной таблице или замена последним в буфере)
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на удаляемый ключ
 * @return Код результата операции (ht_status_t)
 */
ht_status_t removeBoundedRhTable(ht_bounded_rh_t *table,
                                 const void      *key);

/**
 * @brief Освобождает все ресурсы таблицы и обнуляет указатель
 *
 * @param[in,out] table Адрес указателя на хеш-таблицу
 * @return Код результата операции (ht_status_t)
 */
ht_status_t destroyBoundedRhTable(ht_bounded_rh_t **table);


#endif // HT_BOUNDED_RH_H