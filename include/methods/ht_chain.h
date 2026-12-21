/**
 * @file ht_chain.h
 * @brief Интерфейс хеш-таблицы с разрешением коллизий методом цепочек
 */

#ifndef HT_CHAIN_H
#define HT_CHAIN_H

#include "../ht_types.h"

/**
 * @struct ht_chain_node
 * @brief Узел односвязного списка для хранения пары ключ-значение в бакете
 */
typedef struct ht_chain_node {
    const void           *key;   ///< Указатель на ключ элемента
    void                 *value; ///< Указатель на значение элемента
    struct ht_chain_node *next;  ///< Указатель на следующий узел в цепочке
} ht_chain_node_t;

/**
 * @struct ht_chain_t
 * @brief Структура хеш-таблицы на основе метода цепочек
 */
typedef struct {
    ht_chain_node_t **buckets;         ///< Массив указателей на головы цепочек
    size_t            cap;             ///< Текущее количество бакетов
    size_t            size;            ///< Текущее количество хранимых элементов

    double            max_load_factor; ///< Максимально допустимый коэффициент заполнения
    ht_hash_func_t    hash_func;       ///< Функция хеширования ключей
    ht_cmp_func_t     cmp_func;        ///< Функция сравнения ключей (0 при равенстве)
    ht_free_func_t    free_key_func;   ///< Деструктор ключа (или NULL)
    ht_free_func_t    free_value_func; ///< Деструктор значения (или NULL)
} ht_chain_t;


/**
 * @brief Создаёт и инициализирует хеш-таблицу с методом цепочек
 *
 * @param[out] out_table Адрес указателя для сохранения созданной таблицы
 * @param[in]  config    Параметры инициализации таблицы
 * @return Код результата операции (ht_status_t)
 */
ht_status_t initChainTable(ht_chain_t       **out_table,
                           const ht_config_t *config);

/**
 * @brief Вставляет пару ключ-значение или обновляет значение существующего ключа
 *
 * При превышении коэффициента заполнения автоматически выполняет рехеширование
 * с увеличением числа бакетов в два раза
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на ключ
 * @param[in]     value Указатель на значение
 * @return Код результата операции (ht_status_t)
 */
ht_status_t insertChainTable(ht_chain_t *table,
                             const void *key,
                             void       *value);

/**
 * @brief Выполняет поиск значения по заданному ключу
 *
 * @param[in]  table     Указатель на хеш-таблицу
 * @param[in]  key       Указатель на искомый ключ
 * @param[out] out_value Адрес указателя для записи найденного значения
 * @return Код результата операции (ht_status_t)
 */
ht_status_t findChainTable(const ht_chain_t *table,
                           const void       *key,
                           void            **out_value);

/**
 * @brief Удаляет элемент с заданным ключом из хеш-таблицы
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на удаляемый ключ
 * @return Код результата операции (ht_status_t)
 */
ht_status_t removeChainTable(ht_chain_t *table,
                             const void *key);

/**
 * @brief Освобождает все ресурсы хеш-таблицы и обнуляет указатель на неё
 *
 * @param[in,out] table Адрес указателя на хеш-таблицу
 * @return Код результата операции (ht_status_t)
 */
ht_status_t destroyChainTable(ht_chain_t **table);


#endif // HT_CHAIN_H