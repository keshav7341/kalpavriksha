#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/* bounded circular buffer shared by all threads */
int *buf;
int cap, front, rear, count;
int producersLeft; /* when this hits 0 no more items will arrive */
pthread_mutex_t lock;
pthread_cond_t not_full, not_empty;

typedef struct {
    int start, end;
} ProdArg;

typedef struct {
    long long sum;
    int cnt;
} ConsArg;

int *data; /* the N input values */

int initializeBuffer(int capacity)
{
    buf = malloc(capacity * sizeof(int));
    if (!buf)
        return -1;
    cap = capacity;
    front = rear = count = 0;
    pthread_mutex_init(&lock, NULL);
    pthread_cond_init(&not_full, NULL);
    pthread_cond_init(&not_empty, NULL);
    return 0;
}

void insert(int value)
{
    pthread_mutex_lock(&lock);
    while (count == cap)
        pthread_cond_wait(&not_full, &lock);
    buf[rear] = value;
    rear = (rear + 1) % cap;
    count++;
    pthread_cond_signal(&not_empty);
    pthread_mutex_unlock(&lock);
}

/* named removeItem because remove() already exists in stdio.h
   returns -1 once the buffer is empty and all producers are done */
int removeItem(void)
{
    pthread_mutex_lock(&lock);
    while (count == 0 && producersLeft > 0)
        pthread_cond_wait(&not_empty, &lock);
    if (count == 0) { /* nothing left, ever */
        pthread_mutex_unlock(&lock);
        return -1;
    }
    int v = buf[front];
    front = (front + 1) % cap;
    count--;
    pthread_cond_signal(&not_full);
    pthread_mutex_unlock(&lock);
    return v;
}

/* called when producers stop (finished or never started) */
void producersDone(int n)
{
    pthread_mutex_lock(&lock);
    producersLeft -= n;
    if (producersLeft == 0)
        pthread_cond_broadcast(&not_empty); /* wake sleeping consumers */
    pthread_mutex_unlock(&lock);
}

void *produce(void *arg)
{
    ProdArg *p = arg;
    for (int i = p->start; i < p->end; i++)
        insert(data[i]);
    producersDone(1);
    return NULL;
}

void *consume(void *arg)
{
    ConsArg *c = arg;
    int v;
    while ((v = removeItem()) != -1) {
        c->cnt++;
        c->sum += v;
    }
    return NULL;
}

void destroyBuffer(void)
{
    pthread_mutex_destroy(&lock);
    pthread_cond_destroy(&not_full);
    pthread_cond_destroy(&not_empty);
    free(buf);
    buf = NULL;
}

int main(void)
{
    int N, P, C, S;

    if (scanf("%d %d %d %d", &N, &P, &C, &S) != 4) {
        printf("Invalid input\n");
        return 1;
    }
    if (N < 1 || N > 100000 || P < 1 || P > 10 || C < 1 || C > 10 || S < 1 ||
        S > 1000) {
        printf("Input out of allowed range\n");
        return 1;
    }

    data = malloc(N * sizeof(int));
    if (!data) {
        printf("memory not alllocated\n");
        return 1;
    }
    for (int i = 0; i < N; i++) {
        if (scanf("%d", &data[i]) != 1 || data[i] <= 0) {
            printf("Element %d is missing or not a positive integer\n", i + 1);
            free(data);
            return 1;
        }
    }

    if (initializeBuffer(S) != 0) {
        printf("memory not alllocated\n");
        free(data);
        return 1;
    }
    producersLeft = P;

    pthread_t prod[10], cons[10];
    ProdArg pargs[10];
    ConsArg cargs[10] = {0};
    int madeP = 0, madeC = 0, failed = 0;

    /* consumers first, so producers can never get stuck on a full buffer */
    for (int i = 0; i < C && !failed; i++) {
        if (pthread_create(&cons[i], NULL, consume, &cargs[i]) != 0)
            failed = 1;
        else
            madeC++;
    }

    /* split input evenly, extra items go to the first few producers */
    int base = N / P, extra = N % P, pos = 0;
    for (int i = 0; i < P && !failed; i++) {
        pargs[i].start = pos;
        pos += base + (i < extra ? 1 : 0);
        pargs[i].end = pos;
        if (pthread_create(&prod[i], NULL, produce, &pargs[i]) != 0)
            failed = 1;
        else
            madeP++;
    }

    if (failed) {
        printf("Could not create all threads\n");
        producersDone(P - madeP); /* let consumers finish and exit */
    }

    for (int i = 0; i < madeP; i++)
        pthread_join(prod[i], NULL);
    for (int i = 0; i < madeC; i++)
        pthread_join(cons[i], NULL);

    if (!failed) {
        int total = 0;
        long long sum = 0;
        for (int i = 0; i < C; i++) {
            total += cargs[i].cnt;
            sum += cargs[i].sum;
        }
        printf("Total elements consumed: %d\n", total);
        printf("Sum of elements: %lld\n", sum);
    }

    destroyBuffer();
    free(data);
    return failed;
}
