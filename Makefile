CXX=g++
CXX_FLAGS=-Wall -O3 -std=c++20

EXE_NAME=main
SRC_FILE=main.cpp utils.cpp
INCLUDES=$(shell  pkg-config --cflags raylib)
LIBS=$(shell  pkg-config --libs raylib)

${EXE_NAME}: ${SRC_FILE}
	${CXX} ${CXX_FLAGS} ${SRC_FILE} \
		 ${INCLUDES} ${LIBS} \
		  -o ${EXE_NAME}

clean:
	rm -f ${EXE_NAME}

.PHONY=clean