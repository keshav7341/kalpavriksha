#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TABLE_SIZE 2003
#define EMPTY -1
#define MAX_PROCESS 100

typedef struct data
{

    char processName[50];
    int burstTime;
    int IOStart;
    int IODuration;
    char *status;
    int executedTime;
    int IORemaining;
    int IODone;
    int completionTime;
} data;

typedef struct hashMap
{
    int PID;
    data *dataNode;

} hashMap;

typedef struct node
{
    int PID;
    struct node *next;
} node;

typedef struct queue
{
    node *front;
    node *rear;
} queue;

hashMap hashTable[TABLE_SIZE];

queue readyQueue;
queue waitingQueue;
queue terminatedQueue;

int pidList[MAX_PROCESS];
int processCount = 0;

int killPID[MAX_PROCESS];
int killTime[MAX_PROCESS];
int killCount = 0;

int hash(int key)
{
    return abs(key) % TABLE_SIZE;
}

/* ---------------- hashmap functions ---------------- */

void initTable()
{
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        hashTable[i].PID = EMPTY;
        hashTable[i].dataNode = NULL;
    }
}

void insert(int pid, data *d)
{
    int index = hash(pid);
    while (hashTable[index].PID != EMPTY)
    {
        index = (index + 1) % TABLE_SIZE;
    }
    hashTable[index].PID = pid;
    hashTable[index].dataNode = d;
}

data *search(int pid)
{
    int index = hash(pid);
    int count = 0;
    while (hashTable[index].PID != EMPTY && count < TABLE_SIZE)
    {
        if (hashTable[index].PID == pid)
        {
            return hashTable[index].dataNode;
        }
        index = (index + 1) % TABLE_SIZE;
        count++;
    }
    return NULL;
}

/* ---------------- queue functions ---------------- */

void initQueue(queue *q)
{
    q->front = NULL;
    q->rear = NULL;
}

int isEmpty(queue *q)
{
    return q->front == NULL;
}

void enqueue(queue *q, int pid)
{
    node *newNode = (node *)malloc(sizeof(node));
    if (newNode == NULL)
    {
        printf("Memory allocation failed\n");
        exit(1);
    }
    newNode->PID = pid;
    newNode->next = NULL;
    if (q->rear == NULL)
    {
        q->front = newNode;
        q->rear = newNode;
    }
    else
    {
        q->rear->next = newNode;
        q->rear = newNode;
    }
}

void removeFromQueue(queue *q, int pid)
{
    node *temp = q->front;
    node *prev = NULL;
    while (temp != NULL)
    {
        if (temp->PID == pid)
        {
            if (prev == NULL)
            {
                q->front = temp->next;
            }
            else
            {
                prev->next = temp->next;
            }
            if (temp == q->rear)
            {
                q->rear = prev;
            }
            free(temp);
            return;
        }
        prev = temp;
        temp = temp->next;
    }
}

int dequeue(queue *q)
{
    if (isEmpty(q))
    {
        return EMPTY;
    }
    int pid = q->front->PID;
    removeFromQueue(q, pid);
    return pid;
}

/* ---------------- input functions ---------------- */

// removes spaces and newline from the end of a string
void trimEnd(char *str)
{
    int len = strlen(str);
    while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\n'))
    {
        str[len - 1] = '\0';
        len--;
    }
}

void takeProcessInput()
{
    int n;
    printf("Enter number of processes: ");
    if (scanf("%d", &n) != 1 || n <= 0 || n > MAX_PROCESS)
    {
        printf("Invalid number of processes (1 to %d allowed)\n", MAX_PROCESS);
        exit(1);
    }
    while (getchar() != '\n')
        ; // clear the leftover newline

    printf("Enter details as: name pid burst io_start io_duration (use - if no IO)\n");
    for (int i = 0; i < n; i++)
    {
        char line[200];
        char *words[4];
        int j;

        if (fgets(line, sizeof(line), stdin) == NULL)
        {
            printf("Input ended early\n");
            exit(1);
        }
        trimEnd(line);

        // last 4 words are pid, burst, io_start, io_duration
        // whatever is left at the start is the name (it can have spaces)
        for (j = 3; j >= 0; j--)
        {
            char *space = strrchr(line, ' ');
            if (space == NULL)
            {
                break;
            }
            words[j] = space + 1;
            *space = '\0';
            trimEnd(line);
        }

        // j >= 0 means less than 4 values were found
        if (j >= 0 || strlen(line) == 0 || strlen(line) >= 50)
        {
            printf("Invalid input (name max 49 characters), enter again\n");
            i--;
            continue;
        }

        int pid = atoi(words[0]);
        data *d = (data *)calloc(1, sizeof(data)); // calloc sets all fields to 0
        if (d == NULL)
        {
            printf("Memory allocation failed\n");
            exit(1);
        }
        strcpy(d->processName, line);
        d->burstTime = atoi(words[1]);
        d->IOStart = atoi(words[2]); // atoi("-") gives 0
        d->IODuration = atoi(words[3]);
        d->status = "READY";

        insert(pid, d);
        enqueue(&readyQueue, pid);
        pidList[processCount] = pid;
        processCount++;
    }
}

void takeKillInput()
{
    int k;
    printf("Enter number of kill events: ");
    if (scanf("%d", &k) != 1 || k < 0 || k > MAX_PROCESS)
    {
        printf("Invalid number of kill events (0 to %d allowed)\n", MAX_PROCESS);
        exit(1);
    }

    if (k > 0)
    {
        printf("Enter kill events as: KILL pid time\n");
    }
    for (int i = 0; i < k; i++)
    {
        char word[10];
        if (scanf("%9s %d %d", word, &killPID[i], &killTime[i]) != 3)
        {
            printf("Invalid kill event\n");
            exit(1);
        }
    }
    killCount = k;
}

/* ---------------- scheduler functions ---------------- */

void applyKills(int time, int *running, int *done)
{
    for (int i = 0; i < killCount; i++)
    {
        if (killTime[i] != time)
        {
            continue;
        }
        int pid = killPID[i];
        data *p = search(pid);
        if (p == NULL || strcmp(p->status, "TERMINATED") == 0 || strcmp(p->status, "KILLED") == 0)
        {
            continue;
        }

        if (*running == pid)
        {
            *running = EMPTY;
        }
        removeFromQueue(&readyQueue, pid);
        removeFromQueue(&waitingQueue, pid);

        p->status = "KILLED";
        p->completionTime = time;
        enqueue(&terminatedQueue, pid);
        (*done)++;
    }
}

void updateIO()
{
    node *temp = waitingQueue.front;
    while (temp != NULL)
    {
        int pid = temp->PID;
        temp = temp->next; // move ahead first because node may get removed

        data *p = search(pid);
        if (p == NULL)
        {
            continue;
        }
        p->IORemaining--;
        if (p->IORemaining == 0)
        {
            removeFromQueue(&waitingQueue, pid);
            p->status = "READY";
            enqueue(&readyQueue, pid);
        }
    }
}

void runScheduler()
{
    int time = 0;
    int running = EMPTY;
    int done = 0;

    printf("\n--- CPU Log ---\n");

    while (done < processCount)
    {

        applyKills(time, &running, &done);
        if (done == processCount)
        {
            break;
        }

        if (running == EMPTY)
        {
            running = dequeue(&readyQueue); // gives EMPTY if queue is empty
        }

        data *p = search(running); // NULL when CPU is idle
        if (p != NULL)
        {
            p->status = "RUNNING";
            p->executedTime++;
            printf("[time %d - %d] CPU: %s (PID %d)\n", time, time + 1, p->processName, running);
        }
        else
        {
            running = EMPTY;
            printf("[time %d - %d] CPU: idle\n", time, time + 1);
        }

        sleep(1); // one time unit
        updateIO();
        time++;

        if (p != NULL)
        {
            if (p->executedTime == p->burstTime)
            {
                p->status = "TERMINATED";
                p->completionTime = time;
                enqueue(&terminatedQueue, running);
                done++;
                running = EMPTY;
            }
            else if (p->IODuration > 0 && p->IODone == 0 && p->executedTime == p->IOStart)
            {
                p->status = "WAITING";
                p->IORemaining = p->IODuration;
                p->IODone = 1;
                enqueue(&waitingQueue, running);
                running = EMPTY;
            }
        }
    }
}

/* ---------------- output ---------------- */

void printResult()
{
    printf("\n%-6s %-20s %-5s %-5s %-15s %-12s %-8s\n", "PID", "Name", "CPU", "IO", "Status", "Turnaround", "Waiting");

    for (int i = 0; i < processCount; i++)
    {
        data *p = search(pidList[i]);
        if (p == NULL)
        {
            continue;
        }

        // arrival time is 0, so turnaround = completion time
        char statusText[20] = "OK", turnaround[10] = "-", waiting[10] = "-";
        if (strcmp(p->status, "KILLED") == 0)
        {
            sprintf(statusText, "KILLED at %d", p->completionTime);
        }
        else
        {
            sprintf(turnaround, "%d", p->completionTime);
            sprintf(waiting, "%d", p->completionTime - p->burstTime);
        }
        printf("%-6d %-20s %-5d %-5d %-15s %-12s %-8s\n", pidList[i], p->processName, p->burstTime, p->IODuration, statusText, turnaround, waiting);
    }

    // remove all processes from terminated queue
    while (!isEmpty(&terminatedQueue))
    {
        dequeue(&terminatedQueue);
    }
}

void freeMemory()
{
    for (int i = 0; i < processCount; i++)
    {
        free(search(pidList[i])); // free(NULL) does nothing
    }
}

int main()
{
    initTable();
    initQueue(&readyQueue);
    initQueue(&waitingQueue);
    initQueue(&terminatedQueue);

    takeProcessInput();
    takeKillInput();

    runScheduler();
    printResult();

    freeMemory();
    return 0;
}