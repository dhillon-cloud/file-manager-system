CC     = gcc
CFLAGS = -Wall -Wextra -std=c99
TARGET = file_manager

.PHONY: run test clean

$(TARGET): file_manager.c
	$(CC) $(CFLAGS) -o $(TARGET) file_manager.c

run: $(TARGET)
	./$(TARGET)

test:
	python3 test_file_manager.py

clean:
	rm -f $(TARGET) $(TARGET).exe
