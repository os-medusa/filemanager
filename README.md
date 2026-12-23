# File Manager

Cutefish File Manager, simple to use, beautiful, and retain the classic PC interactive design.

<img src="screenshots/filemanager.png" alt="File Manager" width="945">

## Details pane

Click the information button in the toolbar, choose **View → Details Pane**, or
press **Alt+P** to show or hide the right-hand pane. Select a file to see its
name, type, size, location, modification and creation dates, and a thumbnail or
text excerpt when supported. The setting is remembered across browser windows.

## Dependencies

File Manager is built on [cutefish-toolkit](https://github.com/cutefishos/cutefish-toolkit) and
the files library of [cutefish-framework](https://github.com/cutefishos/cutefish-framework);
install them first. The mount service needs FUSE, libssh, libsmbclient, libmtp and
libudev, and zlib, bzip2, liblzma and LZFSE for disk images; archives need libarchive
and libzip. Image drops use libcurl. GoogleTest for the tests.

Debian/Ubuntu:

```shell
sudo apt install build-essential cmake pkg-config libicu-dev libarchive-dev libzip-dev \
    libfuse3-dev libssh-dev libsmbclient-dev libmtp-dev libudev-dev zlib1g-dev libbz2-dev \
    liblzma-dev liblzfse-dev libgtest-dev libcurl4-openssl-dev
```

## Build

```shell
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

## Tests

```shell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## License

BSD-3-Clause; see [LICENSE](LICENSE).
