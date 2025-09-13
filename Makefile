CFLAGS += -g3 -Wall

all: main

bch_codec.o: ./bch_codec/bch_codec.c ./bch_codec/bch_codec.h
	cd ./bch_codec/; make

main: bch_codec.o main.c
	$(CC) main.c ./bch_codec/bch_codec.o  -o main

clean:
	@rm -f ./bch_codec/*.o
	@rm -f ./*.o
	@rm -f ./main

