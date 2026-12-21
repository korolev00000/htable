#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "htable.h"
#include "methods/ht_chain.h"
#include "methods/ht_double_hash.h"
#include "methods/ht_robin_hood.h"
#include "methods/ht_bounded_rh.h"

#define BENCH_RUNS 5

volatile uint64_t g_sink = 0;

const ht_method_t ALL_METHODS[4] = {
    HT_METHOD_CHAIN,
    HT_METHOD_DOUBLE_HASH,
    HT_METHOD_ROBIN_HOOD,
    HT_METHOD_BOUNDED_RH
};

const char *METHOD_NAMES[4] = {
    "chain",
    "double_hash",
    "robin_hood",
    "bounded_rh"
};

double now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

double median_val(double *arr, size_t n)
{
    for (size_t i = 1; i < n; i++)
    {
        double key = arr[i];
        size_t j = i;
        while (j > 0 && arr[j - 1] > key)
        {
            arr[j] = arr[j - 1];
            j--;
        }
        arr[j] = key;
    }
    return arr[n / 2];
}

uint64_t xorshift64(uint64_t *state)
{
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return x;
}

uint64_t *gen_unique_keys(size_t   n,
                          uint64_t start,
                          uint64_t seed)
{
    uint64_t *keys = malloc(n * sizeof(uint64_t));
    assert(keys != NULL);

    for (size_t i = 0; i < n; i++)
    {
        keys[i] = start + (uint64_t)i;
    }

    uint64_t st = seed;
    for (size_t i = n - 1; i > 0; i--)
    {
        size_t j = (size_t)(xorshift64(&st) % (i + 1));
        uint64_t tmp = keys[i];
        keys[i] = keys[j];
        keys[j] = tmp;
    }
    return keys;
}

/* ===  Хеш-функции и компаратор ===  */

size_t hash_u64(const void *key)
{
    uint64_t x = *(const uint64_t *)key;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    x = x ^ (x >> 31);
    return (size_t)x;
}

size_t step_hash_u64(const void *key)
{
    uint64_t x = (*(const uint64_t *)key) ^ 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    x = x ^ (x >> 31);
    return (size_t)x;
}

// Слабая хеш-функция с локальной кластеризацией
//   (по 4 ключа на один слот в блоках по 8)
size_t hash_clustered_u64(const void *key)
{
    uint64_t x = *(const uint64_t *)key;
    uint64_t group = (x >> 3) * 8ULL;
    return (size_t)(group + (x & 1ULL));
}

int cmp_u64(const void *a, const void *b)
{
    uint64_t va = *(const uint64_t *)a;
    uint64_t vb = *(const uint64_t *)b;
    return (va > vb) - (va < vb);
}

ht_config_t make_cfg(size_t         init_cap,
                     double         max_lf,
                     ht_hash_func_t hfunc)
{
    ht_config_t cfg;
    cfg.initial_capacity  = init_cap;
    cfg.max_load_factor   = max_lf;
    cfg.max_probe_dist    = 0;
    cfg.overflow_capacity = 0;
    cfg.hash_func         = hfunc;
    cfg.step_hash_func    = step_hash_u64;
    cfg.cmp_func          = cmp_u64;
    cfg.free_key_func     = NULL;
    cfg.free_value_func   = NULL;
    return cfg;
}


/* === Прогон 4 операций (insert, find_hit, find_miss, remove) === */

typedef struct {
    double insert_ns;
    double find_hit_ns;
    double find_miss_ns;
    double remove_ns;
    size_t final_cap;
} ops_result_t;

ops_result_t measure_basic_ops(ht_method_t    method,
                               ht_config_t    cfg,
                               const uint64_t *keys,
                               const uint64_t *miss_keys,
                               size_t         n)
{
    double ins[BENCH_RUNS], hit[BENCH_RUNS], miss[BENCH_RUNS], rem[BENCH_RUNS];
    size_t last_cap = 0;

    for (size_t r = 0; r <= BENCH_RUNS; r++) // r == 0 — прогрев
    {
        htable_t *tbl = NULL;
        assert(initHashTable(&tbl, method, &cfg) == HT_OK);

        double t0 = now_ns();
        for (size_t i = 0; i < n; i++)
        {
            assert(insertHashTable(tbl, &keys[i], (void *)&keys[i]) == HT_OK);
        }
        double t1 = now_ns();

        last_cap = getHashTableCap(tbl);

        uint64_t acc = 0;
        double t2 = now_ns();
        for (size_t i = 0; i < n; i++)
        {
            void *out = NULL;
            if (findHashTable(tbl, &keys[i], &out) == HT_OK && out != NULL)
                acc += *(const uint64_t *)out;
        }
        double t3 = now_ns();

        double t4 = now_ns();
        for (size_t i = 0; i < n; i++)
        {
            void *out = NULL;
            if (findHashTable(tbl, &miss_keys[i], &out) == HT_OK)
                acc++;
        }
        double t5 = now_ns();
        g_sink ^= acc;

        double t6 = now_ns();
        for (size_t i = 0; i < n; i++)
        {
            assert(removeHashTable(tbl, &keys[i]) == HT_OK);
        }
        double t7 = now_ns();

        assert(destroyHashTable(&tbl) == HT_OK);

        if (r > 0)
        {
            size_t idx = r - 1;
            ins[idx]  = (t1 - t0) / (double)n;
            hit[idx]  = (t3 - t2) / (double)n;
            miss[idx] = (t5 - t4) / (double)n;
            rem[idx]  = (t7 - t6) / (double)n;
        }
    }

    ops_result_t res;
    res.insert_ns    = median_val(ins, BENCH_RUNS);
    res.find_hit_ns  = median_val(hit, BENCH_RUNS);
    res.find_miss_ns = median_val(miss, BENCH_RUNS);
    res.remove_ns    = median_val(rem, BENCH_RUNS);
    res.final_cap    = last_cap;
    return res;
}



/*
    Эксперимент 1:
    Влияние коэффициента заполнения alpha при фиксированной базе M
*/
static void run_exp1_load_factor(void)
{
    FILE *f = fopen("tests/results/exp1_load_factor.csv", "w");
    assert(f != NULL);
    fprintf(f, "method,alpha,n,final_cap,insert_ns,find_hit_ns,find_miss_ns,remove_ns\n");

    const size_t base_cap = 131072; // 2^17
    const double alphas[4] = {0.50, 0.65, 0.75, 0.85};

    printf("[1/5] Experiment 1: load factor...\n");

    for (size_t a = 0; a < 4; a++)
    {
        size_t n = (size_t)(alphas[a] * (double)base_cap);
        uint64_t *keys = gen_unique_keys(n, 1, 1001 + a);
        uint64_t *miss = gen_unique_keys(n, 10000000ULL, 2001 + a);

        for (size_t m = 0; m < 4; m++)
        {
            ht_config_t cfg = make_cfg(base_cap, 0.95, hash_u64);
            ops_result_t res = measure_basic_ops(ALL_METHODS[m], cfg, keys, miss, n);
            fprintf(f, "%s,%.2f,%zu,%zu,%.2f,%.2f,%.2f,%.2f\n",
                    METHOD_NAMES[m], alphas[a], n, res.final_cap,
                    res.insert_ns, res.find_hit_ns, res.find_miss_ns, res.remove_ns);
        }

        free(keys);
        free(miss);
    }

    fclose(f);
}


/* 
    Эксперимент 2:
    Масштабируемость по числу элементов N (alpha_max = 0.75)
*/
static void run_exp2_scaling(void)
{
    FILE *f = fopen("tests/results/exp2_scaling.csv", "w");
    assert(f != NULL);
    fprintf(f, "method,n,final_cap,insert_ns,find_hit_ns,find_miss_ns,remove_ns\n");

    const size_t sizes[6] = {10000, 25000, 50000, 100000, 250000, 500000};

    printf("[2/5] Experiment 2: scaling by N...\n");

    for (size_t s = 0; s < 6; s++)
    {
        size_t n = sizes[s];
        uint64_t *keys = gen_unique_keys(n, 1, 3001 + s);
        uint64_t *miss = gen_unique_keys(n, 20000000ULL, 4001 + s);

        for (size_t m = 0; m < 4; m++)
        {
            ht_config_t cfg = make_cfg(16, 0.75, hash_u64);
            ops_result_t res = measure_basic_ops(ALL_METHODS[m], cfg, keys, miss, n);
            fprintf(f, "%s,%zu,%zu,%.2f,%.2f,%.2f,%.2f\n",
                    METHOD_NAMES[m], n, res.final_cap,
                    res.insert_ns, res.find_hit_ns, res.find_miss_ns, res.remove_ns);
        }

        free(keys);
        free(miss);
    }

    fclose(f);
}


/* 
    Эксперимент 3:
    Сценарии нагрузки (random, churn, clustered)
*/
static void run_exp3_workloads(void)
{
    FILE *f = fopen("tests/results/exp3_workloads.csv", "w");
    assert(f != NULL);
    fprintf(f, "scenario,method,primary_ns,find_hit_ns,find_miss_ns\n");

    printf("[3/5] Experiment 3: workload scenarios...\n");

    // Сценарий 1: random (N = 100 000)
    {
        const size_t n = 100000;
        uint64_t *keys = gen_unique_keys(n, 1, 5001);
        uint64_t *miss = gen_unique_keys(n, 30000000ULL, 5002);

        for (size_t m = 0; m < 4; m++)
        {
            ht_config_t cfg = make_cfg(16, 0.75, hash_u64);
            ops_result_t res = measure_basic_ops(ALL_METHODS[m], cfg, keys, miss, n);
            fprintf(f, "random,%s,%.2f,%.2f,%.2f\n",
                    METHOD_NAMES[m], res.insert_ns, res.find_hit_ns, res.find_miss_ns);
        }
        free(keys);
        free(miss);
    }

    // Сценарий 2: churn (50 000 активных, 200 000 циклов удаление + новая вставка)
    {
        const size_t active_n = 50000;
        const size_t ops      = 200000;
        const size_t pool_n   = active_n + ops;

        uint64_t *pool = gen_unique_keys(pool_n, 1, 6001);
        uint64_t *miss = gen_unique_keys(active_n, 40000000ULL, 6002);

        for (size_t m = 0; m < 4; m++)
        {
            double churn_t[BENCH_RUNS], hit_t[BENCH_RUNS], miss_t[BENCH_RUNS];
            ht_config_t cfg = make_cfg(16, 0.75, hash_u64);

            for (size_t r = 0; r <= BENCH_RUNS; r++)
            {
                htable_t *tbl = NULL;
                assert(initHashTable(&tbl, ALL_METHODS[m], &cfg) == HT_OK);

                for (size_t i = 0; i < active_n; i++)
                {
                    assert(insertHashTable(tbl, &pool[i], (void *)&pool[i]) == HT_OK);
                }

                double t0 = now_ns();
                for (size_t step = 0; step < ops; step++)
                {
                    size_t del_idx = step;
                    size_t add_idx = active_n + step;
                    assert(removeHashTable(tbl, &pool[del_idx]) == HT_OK);
                    assert(insertHashTable(tbl, &pool[add_idx], (void *)&pool[add_idx]) == HT_OK);
                }
                double t1 = now_ns();

                // После ops шагов активны ключи pool[ops .. ops + active_n - 1]
                uint64_t acc = 0;
                double t2 = now_ns();
                for (size_t i = 0; i < active_n; i++)
                {
                    void *out = NULL;
                    if (findHashTable(tbl, &pool[ops + i], &out) == HT_OK && out != NULL)
                        acc += *(const uint64_t *)out;
                }
                double t3 = now_ns();

                double t4 = now_ns();
                for (size_t i = 0; i < active_n; i++)
                {
                    void *out = NULL;
                    if (findHashTable(tbl, &miss[i], &out) == HT_OK)
                        acc++;
                }
                double t5 = now_ns();
                g_sink ^= acc;

                assert(destroyHashTable(&tbl) == HT_OK);

                if (r > 0)
                {
                    size_t idx = r - 1;
                    churn_t[idx] = (t1 - t0) / (double)(ops * 2); // нс на 1 операцию (del или ins)
                    hit_t[idx]   = (t3 - t2) / (double)active_n;
                    miss_t[idx]  = (t5 - t4) / (double)active_n;
                }
            }

            fprintf(f, "churn,%s,%.2f,%.2f,%.2f\n",
                    METHOD_NAMES[m],
                    median_val(churn_t, BENCH_RUNS),
                    median_val(hit_t, BENCH_RUNS),
                    median_val(miss_t, BENCH_RUNS));
        }
        free(pool);
        free(miss);
    }

    // Сценарий 3: clustered (N = 100 000, слабая кластеризующая хеш-функция)
    {
        const size_t n = 100000;
        uint64_t *keys = gen_unique_keys(n, 0, 7001);
        uint64_t *miss = gen_unique_keys(n, 50000000ULL, 7002);

        for (size_t m = 0; m < 4; m++)
        {
            ht_config_t cfg = make_cfg(16, 0.75, hash_clustered_u64);
            ops_result_t res = measure_basic_ops(ALL_METHODS[m], cfg, keys, miss, n);
            fprintf(f, "clustered,%s,%.2f,%.2f,%.2f\n",
                    METHOD_NAMES[m], res.insert_ns, res.find_hit_ns, res.find_miss_ns);
        }
        free(keys);
        free(miss);
    }

    fclose(f);
}


/*
    Эксперимент 4: Подбор параметров гибридного метода (d_max и C_пер)
*/
static void run_exp4_hybrid_params(void)
{
    FILE *f = fopen("tests/results/exp4_hybrid_params.csv", "w");
    assert(f != NULL);
    fprintf(f, "d_max,overflow_cap,insert_ns,find_hit_ns,find_miss_ns,rehash_count,final_cap,final_overflow,max_actual_dib\n");

    const size_t n = 100000;
    const size_t d_values[5] = {4, 8, 12, 16, 32};
    const size_t c_values[3] = {8, 16, 32};

    uint64_t *keys = gen_unique_keys(n, 1, 8001);
    uint64_t *miss = gen_unique_keys(n, 60000000ULL, 8002);

    printf("[4/5] Experiment 4: hybrid parameters (d_max, C_per)...\n");

    for (size_t di = 0; di < 5; di++)
    {
        for (size_t ci = 0; ci < 3; ci++)
        {
            double ins[BENCH_RUNS], hit[BENCH_RUNS], miss_t[BENCH_RUNS];
            size_t last_rehashes = 0, last_cap = 0, last_over = 0, last_max_dib = 0;

            ht_config_t cfg = make_cfg(16, 0.85, hash_u64);
            cfg.max_probe_dist    = d_values[di];
            cfg.overflow_capacity = c_values[ci];

            for (size_t r = 0; r <= BENCH_RUNS; r++)
            {
                ht_bounded_rh_t *tbl = NULL;
                assert(initBoundedRhTable(&tbl, &cfg) == HT_OK);

                size_t rehashes = 0;
                size_t prev_cap = tbl->cap;

                double t0 = now_ns();
                for (size_t i = 0; i < n; i++)
                {
                    assert(insertBoundedRhTable(tbl, &keys[i], (void *)&keys[i]) == HT_OK);
                    if (tbl->cap != prev_cap)
                    {
                        rehashes++;
                        prev_cap = tbl->cap;
                    }
                }
                double t1 = now_ns();

                size_t max_dib = 0;
                for (size_t i = 0; i < tbl->cap; i++)
                {
                    if (tbl->slots[i].is_occupied && tbl->slots[i].probe_dist > max_dib)
                        max_dib = tbl->slots[i].probe_dist;
                }
                last_rehashes = rehashes;
                last_cap      = tbl->cap;
                last_over     = tbl->over_slots_size;
                last_max_dib  = max_dib;

                uint64_t acc = 0;
                double t2 = now_ns();
                for (size_t i = 0; i < n; i++)
                {
                    void *out = NULL;
                    if (findBoundedRhTable(tbl, &keys[i], &out) == HT_OK && out != NULL)
                        acc += *(const uint64_t *)out;
                }
                double t3 = now_ns();

                double t4 = now_ns();
                for (size_t i = 0; i < n; i++)
                {
                    void *out = NULL;
                    if (findBoundedRhTable(tbl, &miss[i], &out) == HT_OK)
                        acc++;
                }
                double t5 = now_ns();
                g_sink ^= acc;

                assert(destroyBoundedRhTable(&tbl) == HT_OK);

                if (r > 0)
                {
                    size_t idx = r - 1;
                    ins[idx]    = (t1 - t0) / (double)n;
                    hit[idx]    = (t3 - t2) / (double)n;
                    miss_t[idx] = (t5 - t4) / (double)n;
                }
            }

            fprintf(f, "%zu,%zu,%.2f,%.2f,%.2f,%zu,%zu,%zu,%zu\n",
                    d_values[di], c_values[ci],
                    median_val(ins, BENCH_RUNS),
                    median_val(hit, BENCH_RUNS),
                    median_val(miss_t, BENCH_RUNS),
                    last_rehashes, last_cap, last_over, last_max_dib);
        }
    }

    free(keys);
    free(miss);
    fclose(f);
}


/* 
    Эксперимент 5: Потребление памяти (байт на хранимый элемент)
*/
static void run_exp5_memory(void)
{
    FILE *f = fopen("tests/results/exp5_memory.csv", "w");
    assert(f != NULL);
    fprintf(f, "method,n,cap,total_bytes,bytes_per_elem\n");

    const size_t sizes[5] = {10000, 50000, 100000, 250000, 500000};

    printf("[5/5] Experiment 5: memory usage...\n");

    for (size_t s = 0; s < 5; s++)
    {
        size_t n = sizes[s];
        uint64_t *keys = gen_unique_keys(n, 1, 9001 + s);
        ht_config_t cfg = make_cfg(16, 0.75, hash_u64);

        // Chain
        {
            ht_chain_t *t = NULL;
            assert(initChainTable(&t, &cfg) == HT_OK);
            for (size_t i = 0; i < n; i++)
                assert(insertChainTable(t, &keys[i], (void *)&keys[i]) == HT_OK);

            size_t bytes = sizeof(ht_chain_t)
                         + t->cap * sizeof(ht_chain_node_t *)
                         + t->size * sizeof(ht_chain_node_t);
            fprintf(f, "chain,%zu,%zu,%zu,%.2f\n", n, t->cap, bytes, (double)bytes / (double)n);
            assert(destroyChainTable(&t) == HT_OK);
        }

        // Double hash
        {
            ht_double_t *t = NULL;
            assert(initDoubleTable(&t, &cfg) == HT_OK);
            for (size_t i = 0; i < n; i++)
                assert(insertDoubleTable(t, &keys[i], (void *)&keys[i]) == HT_OK);

            size_t bytes = sizeof(ht_double_t)
                         + t->cap * sizeof(ht_double_slot_t);
            fprintf(f, "double_hash,%zu,%zu,%zu,%.2f\n", n, t->cap, bytes, (double)bytes / (double)n);
            assert(destroyDoubleTable(&t) == HT_OK);
        }

        // Robin Hood
        {
            ht_robin_hood_t *t = NULL;
            assert(initRobinHoodTable(&t, &cfg) == HT_OK);
            for (size_t i = 0; i < n; i++)
                assert(insertRobinHoodTable(t, &keys[i], (void *)&keys[i]) == HT_OK);

            size_t bytes = sizeof(ht_robin_hood_t)
                         + t->cap * sizeof(ht_rh_slot_t);
            fprintf(f, "robin_hood,%zu,%zu,%zu,%.2f\n", n, t->cap, bytes, (double)bytes / (double)n);
            assert(destroyRobinHoodTable(&t) == HT_OK);
        }

        // Bounded Robin Hood
        {
            ht_bounded_rh_t *t = NULL;
            assert(initBoundedRhTable(&t, &cfg) == HT_OK);
            for (size_t i = 0; i < n; i++)
                assert(insertBoundedRhTable(t, &keys[i], (void *)&keys[i]) == HT_OK);

            size_t bytes = sizeof(ht_bounded_rh_t)
                         + t->cap * sizeof(ht_brh_slot_t)
                         + t->over_slots_cap * sizeof(ht_brh_slot_t);
            fprintf(f, "bounded_rh,%zu,%zu,%zu,%.2f\n", n, t->cap, bytes, (double)bytes / (double)n);
            assert(destroyBoundedRhTable(&t) == HT_OK);
        }

        free(keys);
    }

    fclose(f);
}

int main(void)
{
    run_exp1_load_factor();
    run_exp2_scaling();
    run_exp3_workloads();
    run_exp4_hybrid_params();
    run_exp5_memory();

    printf("Benchmarks finished. Checksum: %llu\n", (unsigned long long)g_sink);
    return 0;
}