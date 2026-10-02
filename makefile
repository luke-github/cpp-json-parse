CXX = g++
CXXFLAGS = -std=c++17 -march=native

SOURCES = test.cpp third_party/tracy/public/TracyClient.cpp third_party/simdjson/singleheader/simdjson.cpp
TARGET = parser

quick:
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SOURCES)

profile:
	$(CXX) $(CXXFLAGS) -O2 -DTRACY_ENABLE -o parserprofile $(SOURCES)

clean:
	rm -f $(TARGET)
