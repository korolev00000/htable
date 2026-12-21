/**
 * @file ht_robin_hood.h
 * @brief Интерфейс хеш-таблицы с методом Робин Гуда
 */

#ifndef HT_ROBIN_HOOD_H
#define HT_ROBIN_HOOD_H

#include <stdbool.h>
#include <stdint.h>
#include "../ht_types.h"

/**
 * @struct ht_rh_slot_t
 * @brief Ячейка таблицы Робин Гуда с хранением расстояния пробирования (PSL)
 */
typedef struct {
    const void *key;         ///< Указатель на ключ
    void       *value;       ///< Указатель на значение
    uint32_t    probe_dist;  ///< Расстояние от идеального индекса
    bool        is_occupied; ///< Флаг занятости ячейки
} ht_rh_slot_t;

/**
 * @struct ht_robin_hood_t
 * @brief Структура хеш-таблицы с методом Робин Гуда
 */
typedef struct {
    ht_rh_slot_t  *slots;           ///< Массив ячеек таблицы
    size_t         cap;             ///< Размер массива ячеек
    size_t         size;            ///< Число хранимых элементов

    double         max_load_factor; ///< Максимальный коэффициент заполнения
    ht_hash_func_t hash_func;       ///< Функция хеширования ключей
    ht_cmp_func_t  cmp_func;        ///< Функция сравнения ключей
    ht_free_func_t free_key_func;   ///< Деструктор ключа (или NULL)
    ht_free_func_t free_value_func; ///< Деструктор значения (или NULL)
} ht_robin_hood_t;


/**
 * @brief Создаёт и инициализирует хеш-таблицу с методом Робин Гуда
 *
 * @param[out] out_table Адрес указателя для сохранения созданной таблицы
 * @param[in]  config    Параметры инициализации таблицы
 * @return Код результата операции (ht_status_t)
 */
ht_status_t initRobinHoodTable(ht_robin_hood_t  **out_table,
                               const ht_config_t *config);

/**
 * @brief Вставляет пару ключ-значение с выравниванием длин пробирования (PSL)
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на ключ
 * @param[in]     value Указатель на значение
 * @return Код результата операции (ht_status_t)
 */
ht_status_t insertRobinHoodTable(ht_robin_hood_t *table,
                                 const void      *key,
                                 void            *value);

/**
 * @brief Ищет значение по ключу с ранней остановкой по PSL
 *
 * @param[in]  table     Указатель на хеш-таблицу
 * @param[in]  key       Указатель на искомый ключ
 * @param[out] out_value Адрес указателя для записи найденного значения
 * @return Код результата операции (ht_status_t)
 */
ht_status_t findRobinHoodTable(const ht_robin_hood_t *table,
                               const void            *key,
                               void                 **out_value);

/**
 * @brief Удаляет элемент по ключу с обратным сдвигом (backward shift)
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на удаляемый ключ
 * @return Код результата операции (ht_status_t)
 */
ht_status_t removeRobinHoodTable(ht_robin_hood_t *table,
                                 const void      *key);

/**
 * @brief Освобождает все ресурсы таблицы и обнуляет указатель
 *
 * @param[in,out] table Адрес указателя на хеш-таблицу
 * @return Код результата операции (ht_status_t)
 */
ht_status_t destroyRobinHoodTable(ht_robin_hood_t **table);


#endif // HT_ROBIN_HOOD_H