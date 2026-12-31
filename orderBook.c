#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>
#include <errno.h>
#include <limits.h>

struct Order{
    int id;
    char side;
    char name[50];
    int price;
    int quantity;
};

// one side of the book, sorted so the best order is at the END
// buys: lowest price first. sells: highest price first.
// at the same price, the oldest order is closest to the end
struct Side {
    struct Order *items;
    int count;
    int capacity;
};

// shift later orders down over the removed one
void removeOrder(struct Side *side, int index) {
    memmove(&side->items[index], &side->items[index + 1],
            (side->count - index - 1) * sizeof(struct Order));
    side->count--;
}

// put an order in its sorted place; returns 0 if we run out of memory
int insertOrder(struct Side *side, struct Order order) {
    // grow if full
    if (side->count == side->capacity) {
        int newCapacity = side->capacity == 0 ? 10 : side->capacity * 2;
        struct Order *temp = realloc(side->items, newCapacity * sizeof(struct Order));
        if (temp == NULL) {
            printf("Out of memory\n");
            return 0;
        }
        side->items = temp;
        side->capacity = newCapacity;
    }

    // binary search for the first order that is as good as or better than this one
    int low = 0;
    int high = side->count;
    while (low < high) {
        int mid = (low + high) / 2;
        int price = side->items[mid].price;
        int worse = order.side == 'B' ? price < order.price : price > order.price;
        if (worse) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }

    // make a gap there
    memmove(&side->items[low + 1], &side->items[low],
            (side->count - low) * sizeof(struct Order));
    side->items[low] = order;
    side->count++;
    return 1;
}

// trade a new order, then keep what is left of it
// returns 0 if we run out of memory
int addOrder(struct Side *buys, struct Side *sells, struct Order order, int quiet) {
    struct Side *own = order.side == 'B' ? buys : sells;
    struct Side *other = order.side == 'B' ? sells : buys;

    // start at the best price and walk towards worse ones
    for (int i = other->count - 1; i >= 0 && order.quantity > 0; i--) {
        struct Order *waiting = &other->items[i];
        int crosses = order.side == 'B' ? order.price >= waiting->price
                                        : order.price <= waiting->price;
        if (!crosses) break;     // everything further on is worse

        if (strcmp(order.name, waiting->name) != 0) continue;

        int traded = order.quantity < waiting->quantity ? order.quantity : waiting->quantity;
        if (!quiet) {
            printf("#%d matched #%d for %d at %d\n",
                   order.id, waiting->id, traded, waiting->price);
        }
        order.quantity -= traded;
        waiting->quantity -= traded;

        if (waiting->quantity == 0) removeOrder(other, i);
    }

    if (order.quantity > 0) return insertOrder(own, order);
    return 1;
}

void printOrder(struct Order *o) {
    printf("  #%d  %s  price %d  qty %d\n", o->id, o->name, o->price, o->quantity);
}

// highest price at the top, so the best buy and best sell are next to each other
void printBook(struct Side *buys, struct Side *sells) {
    printf("\nSELLS\n");
    for (int i = 0; i < sells->count; i++) printOrder(&sells->items[i]);

    printf("BUYS\n");
    for (int i = buys->count - 1; i >= 0; i--) printOrder(&buys->items[i]);
    printf("\n");
}

// remove the order with this id; returns 0 if it isn't on this side
int cancelOrder(struct Side *side, int id) {
    for (int i = 0; i < side->count; i++) {
        if (side->items[i].id == id) {
            removeOrder(side, i);
            return 1;
        }
    }
    return 0;
}

// turn text into a whole number above 0; returns 0 if it isn't one
int parseNumber(const char *text, int *value) {
    char *end;
    errno = 0;
    long number = strtol(text, &end, 10);

    if (end == text || *end != '\0' || errno != 0 || number <= 0 || number > INT_MAX) {
        return 0;
    }
    *value = (int)number;
    return 1;
}

// ask until we get a valid number; returns 0 if the input ends
int readNumber(const char *prompt, int *value) {
    char text[50];

    while (1) {
        printf("%s", prompt);
        if (scanf("%49s", text) != 1) return 0;

        // throw away the rest of the line
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {}

        if (parseNumber(text, value)) return 1;
        printf("Please enter a whole number above 0\n");
    }
}

// read lines like "B AAPL 150 10" and time how long they take
int runFile(const char *filename, struct Side *buys, struct Side *sells, int *nextId) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        printf("Could not open %s\n", filename);
        return 0;
    }

    char line[200];
    int lineNumber = 0;
    int total = 0;
    clock_t start = clock();

    while (fgets(line, sizeof line, file) != NULL) {
        lineNumber++;

        struct Order order;
        char price[50], quantity[50], extra;
        if (sscanf(line, " %c %49s %49s %49s %c",
                   &order.side, order.name, price, quantity, &extra) != 4
            || (order.side != 'B' && order.side != 'S')
            || !parseNumber(price, &order.price)
            || !parseNumber(quantity, &order.quantity)) {
            printf("Skipping bad line %d\n", lineNumber);
            continue;
        }

        order.id = (*nextId)++;
        if (!addOrder(buys, sells, order, 1)) {
            fclose(file);
            return 0;
        }
        total++;
    }

    double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
    fclose(file);

    printf("Processed %d orders in %.3f seconds, %d still waiting\n",
           total, seconds, buys->count + sells->count);
    return 1;
}

int main(int argc, char *argv[]){
    struct Side buys = {NULL, 0, 0};
    struct Side sells = {NULL, 0, 0};
    int nextId = 1;

    // with a file name: run the file, time it and exit
    if (argc > 1) {
        int ok = runFile(argv[1], &buys, &sells, &nextId);
        free(buys.items);
        free(sells.items);
        return ok ? 0 : 1;
    }

    while (1) {
        char command;

        printf("B=buy, S=sell, P=print, C=cancel, Q=quit: ");
        if (scanf(" %c", &command) != 1) break;
        command = toupper((unsigned char)command);

        if (command == 'Q') break;

        if (command == 'P') {
            printBook(&buys, &sells);
        } else if (command == 'C') {
            int id;
            if (!readNumber("Id to cancel: ", &id)) break;

            if (cancelOrder(&buys, id) || cancelOrder(&sells, id)) {
                printf("Cancelled #%d\n", id);
            } else {
                printf("No waiting order #%d\n", id);
            }
        } else if (command == 'B' || command == 'S') {
            struct Order order;
            order.side = command;

            printf("Name: ");
            if (scanf("%49s", order.name) != 1) break;

            if (!readNumber("Price: ", &order.price)) break;
            if (!readNumber("Quantity: ", &order.quantity)) break;

            order.id = nextId++;
            printf("Added order #%d\n", order.id);
            if (!addOrder(&buys, &sells, order, 0)) break;
        } else {
            printf("Unknown command\n");
        }
    }

    free(buys.items);
    free(sells.items);
    return 0;
}
