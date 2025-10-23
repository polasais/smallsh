CXX=g++-14
CXXFLAGS=-fopenmp

%: %.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

%: %.c
	$(CXX) $(CXXFLAGS) $< -o $@