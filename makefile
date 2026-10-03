CXX = g++
CXXFLAGS = -std=c++17 -march=native

SOURCES = test.cpp third_party/tracy/public/TracyClient.cpp 
TARGET = parser

quick:
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SOURCES) 

profile:
	$(CXX) $(CXXFLAGS) -O2 -DTRACY_ENABLE -o parserprofile $(SOURCES)

clean:
	rm -f $(TARGET)

benchmark:
	$(CXX) $(CXXFLAGS) -O2 -I third_party/rapidjson/include -o parserbenchmark benchmark.cpp
