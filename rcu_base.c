#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <urcu.h>      // Main URCU header
#include <urcu/rculist.h>  // For RCU-linked lists (optional)
#include <urcu/compiler.h> // For compiler macros

// Shared data structure
struct my_data {
    int value;
    struct rcu_head rcu_head;  // Required for call_rcu()
};

// Global RCU-protected pointer
struct my_data *global_data = NULL;

// Reader thread (accesses data without locks)
void *reader_thread(void *arg) {
    struct my_data *data;

    rcu_read_lock();  // Enter RCU read-side critical section

    data = rcu_dereference(global_data);  // Safe dereference
    if (data) {
        printf("Reader %ld: value = %d\n", (long)arg, data->value);
    }

    rcu_read_unlock();  // Exit RCU read-side critical section
    return NULL;
}

// Callback to free old data after grace period
void free_data_callback(struct rcu_head *head) {
    struct my_data *old_data = caa_container_of(head, struct my_data, rcu_head);
    free(old_data);
    printf("Old data safely freed after grace period\n");
}

// Writer thread (updates data)
void *writer_thread(void *arg) {
    struct my_data *new_data = malloc(sizeof(struct my_data));
    new_data->value = *(int *)arg;

    // Publish new data (atomic swap)
    struct my_data *old_data = rcu_xchg_pointer(&global_data, new_data);

    // Schedule old data for deletion after grace period
    if (old_data) {
        call_rcu(&old_data->rcu_head, free_data_callback);
    }

    return NULL;
}

int main() {
    pthread_t readers[3], writer;
    int new_value = 42;

    // Initialize global data
    global_data = malloc(sizeof(struct my_data));
    global_data->value = 0;

    // Create reader threads
    for (long i = 0; i < 3; i++) {
        pthread_create(&readers[i], NULL, reader_thread, (void *)i);
    }

    // Create writer thread
    pthread_create(&writer, NULL, writer_thread, &new_value);

    // Wait for threads
    for (int i = 0; i < 3; i++) {
        pthread_join(readers[i], NULL);
    }
    pthread_join(writer, NULL);

    // Cleanup
    free(global_data);
    return 0;
}