# Build environment for the rpm. Same reason as packaging/deb/Dockerfile: the
# package has to be built against the Qt/KF6 it will run against, and this
# host's Qt 6.12 symbol versions do not exist on Fedora 45.
FROM fedora:latest

RUN dnf install -y --setopt=install_weak_deps=False \
        gcc-c++ \
        cmake \
        binutils \
        qt6-qtbase-devel \
        kf6-ktexteditor-devel \
        kf6-kcoreaddons-devel \
        kf6-ki18n-devel \
        rpm-build \
    && dnf clean all
