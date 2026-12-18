# See LICENSE file for copyright and license details.
FROM registry.fedoraproject.org/fedora:45

RUN dnf -y install gcc make SDL2-devel SDL2_image-devel mesa-dri-drivers \
	mesa-libGL mesa-libEGL libwayland-client libwayland-cursor \
	libwayland-egl libxkbcommon libdecor && dnf clean all

WORKDIR /hidamari
COPY Makefile config.mk *.c *.h ./
COPY res res
COPY apso apso
RUN make -C apso clean all apso-tool-vis && make clean all hidamari-pso

ENV PATH=/hidamari:/hidamari/apso:$PATH
CMD ["hidamari"]
