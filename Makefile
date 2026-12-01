SOURCES=hdspeconf.cpp SndCard.cpp SndControl.cpp \
	HDSPeCard.cpp TCO.cpp Aio.cpp AioPro.cpp RayDAT.cpp AES.cpp MADI.cpp \
	NoCardsPanel.cpp TCOPanel.cpp AioPanel.cpp AioProPanel.cpp \
	RayDATPanel.cpp AESPanel.cpp MADIPanel.cpp
OBJECTS=${SOURCES:.cpp=.o}

# Everything except main() (hdspeconf.cpp), for the unit tests.
LIB_OBJECTS=$(filter-out hdspeconf.o,$(OBJECTS))

CXX ?= g++
# wx-config is run once per make, not once per compiled file.
WX_CXXFLAGS := $(shell wx-config --cxxflags)
WX_LIBS     := $(shell wx-config --libs)
ifneq ($(MAKECMDGOALS),clean)
ifeq ($(strip $(WX_LIBS)),)
$(error wx-config not found or failed: install the wxWidgets development package (Debian 13: libwxgtk3.2-dev))
endif
endif
# CXXFLAGS, CPPFLAGS and LDFLAGS can be given on the command line or in the
# environment, e.g. the hardening flags of dpkg-buildflags (see the .deb
# workflow).
CXXFLAGS ?= -Wall -g -O2
ALL_CXXFLAGS = $(CPPFLAGS) $(CXXFLAGS) $(WX_CXXFLAGS)
LDLIBS = -lasound $(WX_LIBS)

all: hdspeconf

hdspeconf: $(OBJECTS)
	$(CXX) $(LDFLAGS) -o hdspeconf $(OBJECTS) $(LDLIBS)

depend:
	$(CXX) $(ALL_CXXFLAGS) -MM $(SOURCES) > deps

tests/test_hdspe: tests/test_hdspe.cpp $(LIB_OBJECTS)
	$(CXX) $(ALL_CXXFLAGS) -I. $(LDFLAGS) -o $@ tests/test_hdspe.cpp $(LIB_OBJECTS) $(LDLIBS)

test: tests/test_hdspe
	./tests/test_hdspe

clean:
	-rm -f *.o *~ deps tests/test_hdspe
	touch deps

.PHONY: all depend test clean

.cpp.o:
	$(CXX) -c $(ALL_CXXFLAGS) -o $*.o $*.cpp

include deps
