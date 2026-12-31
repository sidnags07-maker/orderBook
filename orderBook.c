#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>

struct Order{
    int id;
    char side;
    char name[50];
    int price;
    int quantity;
};

int canMatch(struct Order *buy, struct Order *sell) {
    return buy->side == 'B'
        && sell->side == 'S'
        && strcmp(buy->name, sell->name) == 0
        && buy->price >= sell->price;
}

// shift later orders down over the removed one
void removeOrder(struct Order *items, int *count, int index) {
    for (int i = index; i < *count - 1; i++) {
        items[i] = items[i + 1];
    }
    (*count)--;
}

// returns the index of the best match, or -1 if there is none
int findBest(struct Order *items, int count, int newIndex) {
    struct Order *a = &items[newIndex];
    int best = -1;

    for (int i = 0; i < newIndex && i < count; i++) {
        struct Order *b = &items[i];

        if (!canMatch(a, b) && !canMatch(b, a)) {
            continue;
        }

        if (best == -1
            || (a->side == 'B' && b->price < items[best].price)
            || (a->side == 'S' && b->price > items[best].price)) {
            best = i;
        }
    }
    return best;
}

// add an order, then trade it against the waiting ones
// returns 0 if we run out of memory
int addOrder(struct Order **items, int *count, int *capacity,
             struct Order order, int quiet) {
    // grow if full
    if (*count == *capacity) {
        int newCapacity = *capacity * 2;
        struct Order *temp = realloc(*items, newCapacity * sizeof(struct Order));
        if (temp == NULL) {
            printf("Out of memory\n");
            return 0;
        }
        *items = temp;
        *capacity = newCapacity;
    }

    int newIndex = *count;
    (*items)[newIndex] = order;
    (*count)++;

    int best;
    while ((best = findBest(*items, *count, newIndex)) != -1) {
        struct Order *a = &(*items)[newIndex];
        struct Order *b = &(*items)[best];

        int traded = a->quantity < b->quantity ? a->quantity : b->quantity;
        if (!quiet) {
            printf("#%d matched #%d for %d at %d\n", a->id, b->id, traded, b->price);
        }
        a->quantity -= traded;
        b->quantity -= traded;

        int newFilled = (a->quantity == 0);

        if (newFilled) removeOrder(*items, count, newIndex);
        if (b->quantity == 0) {
            removeOrder(*items, count, best);
            newIndex--;          // the new order moved down one slot
        }

        if (newFilled) break;
    }
    return 1;
}

// show the waiting sells, then the waiting buys
void printBook(struct Order *items, int count) {
    char sides[] = {'S', 'B'};

    for (int s = 0; s < 2; s++) {
        printf("\n%s\n", sides[s] == 'S' ? "SELLS" : "BUYS");
        for (int i = 0; i < count; i++) {
            if (items[i].side == sides[s]) {
                printf("  #%d  %s  price %d  qty %d\n",
                       items[i].id, items[i].name, items[i].price, items[i].quantity);
            }
        }
    }
    printf("\n");
}

// remove the order with this id; returns 0 if there isn't one
int cancelOrder(struct Order *items, int *count, int id) {
    for (int i = 0; i < *count; i++) {
        if (items[i].id == id) {
            removeOrder(items, count, i);
            return 1;
        }
    }
    return 0;
}

// read lines like "B AAPL 150 10" and time how long they take
int runFile(const char *filename, struct Order **items, int *count,
            int *capacity, int *nextId) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        printf("Could not open %s\n", filename);
        return 0;
    }

    struct Order order;
    int total = 0;
    clock_t start = clock();

    while (fscanf(file, " %c %49s %d %d",
                  &order.side, order.name, &order.price, &order.quantity) == 4) {
        if ((order.side != 'B' && order.side != 'S')
            || order.price <= 0 || order.quantity <= 0) {
            printf("Skipping bad order after %d good ones\n", total);
            continue;
        }
        order.id = (*nextId)++;
        if (!addOrder(items, count, capacity, order, 1)) {
            fclose(file);
            return 0;
        }
        total++;
    }

    double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
    fclose(file);

    printf("Processed %d orders in %.3f seconds, %d still waiting\n",
           total, seconds, *count);
    return 1;
}

int main(int argc, char *argv[]){
    int capacity = 10;
    int count = 0;
    int nextId = 1;
    struct Order *items = malloc(capacity * sizeof(struct Order));
    if(items == NULL){
        return 1;
    }

    // with a file name: run the file, time it and exit
    if (argc > 1) {
        int ok = runFile(argv[1], &items, &count, &capacity, &nextId);
        free(items);
        return ok ? 0 : 1;
    }

    while (1) {
        char command;

        printf("B=buy, S=sell, P=print, C=cancel, Q=quit: ");
        if (scanf(" %c", &command) != 1) break;
        command = toupper((unsigned char)command);

        if (command == 'Q') break;

        if (command == 'P') {
            printBook(items, count);
        } else if (command == 'C') {
            int id;
            printf("Id to cancel: ");
            if (scanf("%d", &id) != 1) break;

            if (cancelOrder(items, &count, id)) {
                printf("Cancelled #%d\n", id);
            } else {
                printf("No waiting order #%d\n", id);
            }
        } else if (command == 'B' || command == 'S') {
            struct Order order;
            order.side = command;

            printf("Name: ");
            if (scanf("%49s", order.name) != 1) break;

            printf("Price: ");
            if (scanf("%d", &order.price) != 1) break;

            printf("Quantity: ");
            if (scanf("%d", &order.quantity) != 1) break;

            if (order.price <= 0 || order.quantity <= 0) {
                printf("Price and quantity must be more than 0\n");
                continue;
            }

            order.id = nextId++;
            printf("Added order #%d\n", order.id);
            if (!addOrder(&items, &count, &capacity, order, 0)) break;
        } else {
            printf("Unknown command\n");
        }
    }

    free(items);
    return 0;
}
