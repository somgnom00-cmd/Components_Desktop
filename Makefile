# Qt Widgets нужен окнам, libcrypto — входу и проверке файлов.
CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -pedantic -MMD -MP
QT_FLAGS = $(shell pkg-config --cflags Qt6Widgets)
QT_LIBS = $(shell pkg-config --libs Qt6Widgets)
CORE = component.o files.o integrity.o account.o storage.o inventory.o
UI = dialogs.o window.o

.PHONY: all run test clean check-qt
all: components

check-qt:
	@pkg-config --exists Qt6Widgets || { echo 'Установите qt6-base-dev и pkg-config'; exit 1; }

$(UI) main.o gui_tests.o: CPPFLAGS += $(QT_FLAGS) -fPIC
$(UI) main.o gui_tests.o: | check-qt

components: main.o $(UI) $(CORE)
	$(CXX) $(LDFLAGS) $^ $(QT_LIBS) -lcrypto -o $@

unit_tests: tests.o $(CORE)
	$(CXX) $(LDFLAGS) $^ -lcrypto -o $@

gui_tests: gui_tests.o $(UI) $(CORE)
	$(CXX) $(LDFLAGS) $^ $(QT_LIBS) -lcrypto -o $@

run: components
	bash run.sh

test: components unit_tests gui_tests
	./unit_tests
	QT_QPA_PLATFORM=offscreen ./gui_tests

clean:
	rm -f components unit_tests gui_tests *.o *.d

-include $(CORE:.o=.d) $(UI:.o=.d) main.d tests.d gui_tests.d
