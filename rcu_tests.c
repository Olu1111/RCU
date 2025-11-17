#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <urcu.h>

// Shared data structure
struct my_data {
    int value;
    struct rcu_head rcu_head;
};

struct my_data *global_data = NULL;

// Correct free function for call_rcu
void free_data_callback(struct rcu_head *head) {
    struct my_data *old_data = caa_container_of(head, struct my_data, rcu_head);
    free(old_data);
    printf("Old data freed after grace period\n");
}

// Reader thread
void *reader_thread(void *arg) {
    rcu_read_lock();
    struct my_data *data = rcu_dereference(global_data);
    printf("Reader %ld: value = %d\n", (long)arg, data->value);
    rcu_read_unlock();
    return NULL;
}

// Writer thread
void *writer_thread(void *arg) {
    struct my_data *new_data = malloc(sizeof(struct my_data));
    new_data->value = *(int *)arg;
    struct my_data *old_data = rcu_xchg_pointer(&global_data, new_data);
    if (old_data) {
        call_rcu(&old_data->rcu_head, free_data_callback);
    }
    return NULL;
}

// Slow reader (holds RCU lock for 2 seconds)
void *slow_reader_thread(void *arg) {
    rcu_read_lock();
    struct my_data *data = rcu_dereference(global_data);
    printf("Slow reader started (will hold for 2 sec)...\n");
    sleep(2);
    printf("Slow reader done: value = %d\n", data->value);
    rcu_read_unlock();
    return NULL;
}

// Test 1: Only writers
void test_only_writers() {
    printf("\n=== TEST 1: Only Writers ===\n");
    pthread_t writers[3];
    int values[] = {10, 20, 30};
    for (int i = 0; i < 3; i++) {
        pthread_create(&writers[i], NULL, writer_thread, &values[i]);
    }
    for (int i = 0; i < 3; i++) {
        pthread_join(writers[i], NULL);
    }
}

// Test 2: Only readers
void test_only_readers() {
    printf("\n=== TEST 2: Only Readers ===\n");
    pthread_t readers[3];
    for (long i = 0; i < 3; i++) {
        pthread_create(&readers[i], NULL, reader_thread, (void *)i);
    }
    for (int i = 0; i < 3; i++) {
        pthread_join(readers[i], NULL);
    }
}

// Test 3: Mixed readers & writers
void test_mixed_readers_writers() {
    printf("\n=== TEST 3: Mixed Readers & Writers ===\n");
    pthread_t readers[2], writers[2];
    int write_values[] = {100, 200};
    for (long i = 0; i < 2; i++) {
        pthread_create(&readers[i], NULL, reader_thread, (void *)i);
    }
    for (int i = 0; i < 2; i++) {
        pthread_create(&writers[i], NULL, writer_thread, &write_values[i]);
    }
    for (int i = 0; i < 2; i++) {
        pthread_join(readers[i], NULL);
    }
    for (int i = 0; i < 2; i++) {
        pthread_join(writers[i], NULL);
    }
}

// Test 4: Long-running readers
void test_long_running_readers() {
    printf("\n=== TEST 4: Long-Running Readers ===\n");
    pthread_t slow_reader, writer;
    int new_value = 999;
    pthread_create(&slow_reader, NULL, slow_reader_thread, NULL);
    sleep(1); // Ensure slow reader starts first
    pthread_create(&writer, NULL, writer_thread, &new_value);
    pthread_join(slow_reader, NULL);
    pthread_join(writer, NULL);
}

int main() {
    // Initialize global data
    global_data = malloc(sizeof(struct my_data));
    global_data->value = 0;

    // Run all tests
    test_only_writers();
    test_only_readers();
    test_mixed_readers_writers();
    test_long_running_readers();

    free(global_data);
    return 0;
}