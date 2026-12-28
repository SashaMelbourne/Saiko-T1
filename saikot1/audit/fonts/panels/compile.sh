set -eu
mkdir -p generic
moc=$(pkg-config --variable=libexecdir Qt6Core)/moc; "${moc}" probe.cpp -o probe.moc
g++ -std=c++20 -shared -fPIC probe.cpp -o generic/fontprobe.so $(pkg-config --cflags --libs Qt6Quick)
