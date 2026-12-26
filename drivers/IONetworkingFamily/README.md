# IONetworkingFamily headers

The public and private-SPI headers of Apple's IONetworkingFamily (tag
`IONetworkingFamily-188`, https://github.com/apple-oss-distributions/IONetworkingFamily),
unchanged, under the Apple Public Source License 2.0 named in each file.

`scripts/build-liuqin-gop-display-27.py` compiles `package/ShengEthernet.cpp`
(en0) against them: the macOS SDK declares the family's reserved virtual slots
unused, while the shipped family uses them.
