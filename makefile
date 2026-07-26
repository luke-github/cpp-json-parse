CXX = g++
CXXFLAGS = -std=c++17

SOURCES = test.cpp third_party/tracy/public/TracyClient.cpp
TARGET = parser

quick:
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SOURCES)

profile:
	$(CXX) $(CXXFLAGS)  -O2 -DTRACY_ENABLE -o $(TARGET) $(SOURCES)

clean:
	rm -f $(TARGET)
