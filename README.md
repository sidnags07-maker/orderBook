# Order Book

A small limit order book written in C. It takes buy and sell orders and matches
them as they arrive.

## Features

- Matches by best price first: a buy takes the cheapest sell, and a sell takes
  the highest buy. Orders at the same price are filled oldest first.
- Trades happen at the price of the order that was already waiting.
- Partial fills: leftover quantity keeps matching, then waits in the book.
- Print the waiting orders, or cancel one by id.
- Process orders from a file and time the run.

## Build and run

```bash
cc -O2 -o orderBook orderBook.c
./orderBook              # interactive
./orderBook orders.txt   # run a file and report the time
```

Interactive commands: `B` buy, `S` sell, `P` print, `C` cancel, `Q` quit.

An order file has one order per line: side (`B` or `S`), name (one word), price
and quantity. Price and quantity are whole numbers above 0.

```
S AAPL 150 10
B AAPL 155 4
```

## Example

```
B=buy, S=sell, P=print, C=cancel, Q=quit: S
Name: AAPL
Price: 150
Quantity: 10
Added order #1
B=buy, S=sell, P=print, C=cancel, Q=quit: B
Name: AAPL
Price: 155
Quantity: 4
Added order #2
#2 matched #1 for 4 at 150
B=buy, S=sell, P=print, C=cancel, Q=quit: P

SELLS
  #1  AAPL  price 150  qty 6
BUYS

```

## Speed

Measured on an Apple M1 Pro, compiled with `-O2`, using random orders for one
stock (buys priced 90 to 100, sells 100 to 110, quantities 1 to 100).

"Before" kept all orders in one unsorted array. "After" keeps buys and sells in
separate arrays sorted by price, with the best order at the end.

| Orders | Before | After   | Speedup | Still waiting |
|-------:|-------:|--------:|--------:|--------------:|
| 10,000 | 0.21 s | 0.022 s |    9.5x |         9,131 |
| 20,000 | 0.88 s | 0.063 s |     14x |        18,224 |
| 40,000 | 3.77 s | 0.233 s |     16x |        36,449 |

To make a test file:

```bash
awk 'BEGIN{srand(1);for(i=0;i<20000;i++){s=rand()<0.5?"B":"S";p=(s=="B")?90+int(rand()*11):100+int(rand()*11);print s,"AAPL",p,1+int(rand()*100)}}' > orders.txt
```

## What's next

- Inserting into a sorted array still shifts the orders after it. A list of
  price levels would avoid that.
- Keep a separate book for each stock, so matching does not step over other
  stocks' orders.
- Cancel by id still searches the book one order at a time.
