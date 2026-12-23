FROM archlinux:base-devel

ARG PKGBUILDS_REPOSITORY=https://github.com/Martchus/PKGBUILDs.git
ARG PKGBUILDS_REF=aa5c006339c808a09fc144b3711dbdb95430fae9
ARG PKGBUILD_PATH=
ARG PKGBUILD_CONVERT_TO=
ARG ASSUME_INSTALLED=
ARG EXTRA_PACKAGES=
ARG INSTALL_CHECKDEPENDS=false

COPY .github/ci/install-pkgbuild-dependencies.sh /usr/local/bin/install-pkgbuild-dependencies.sh

RUN chmod +x /usr/local/bin/install-pkgbuild-dependencies.sh \
 && pacman-key --init \
 && pacman-key --recv-keys B9E36A7275FC61B464B67907E06FE8F53CDC6A4C \
 && pacman-key --finger    B9E36A7275FC61B464B67907E06FE8F53CDC6A4C \
 && pacman-key --lsign-key B9E36A7275FC61B464B67907E06FE8F53CDC6A4C \
 && printf '\n[ownstuff]\nServer = https://ftp.f3l.de/~martchus/$repo/os/$arch\n' >> /etc/pacman.conf \
 && pacman -Sy --verbose --noconfirm --needed archlinux-keyring \
 && pacman -Syu --verbose --noconfirm --needed base-devel pacman-contrib ccache git \
 && git clone --filter=blob:none --no-checkout "$PKGBUILDS_REPOSITORY" /tmp/PKGBUILDs \
 && git -C /tmp/PKGBUILDs fetch --depth 1 origin "$PKGBUILDS_REF" \
 && git -C /tmp/PKGBUILDs checkout --detach FETCH_HEAD \
 && pacman -S --verbose --noconfirm --needed perl-file-copy-recursive perl-mojolicious \
 && if [ -n "$PKGBUILD_CONVERT_TO" ]; then \
      package="${PKGBUILD_PATH%%/*}"; \
      from="$(basename "$(dirname "$PKGBUILD_PATH")")"; \
      (cd /tmp/PKGBUILDs && FORCE_VARIANT_CONVERSION=1 perl devel/conv-variant.pl "$from" "$PKGBUILD_CONVERT_TO" "$package"); \
      PKGBUILD_PATH="$package/$PKGBUILD_CONVERT_TO/PKGBUILD"; \
    fi \
 && pkgbuild= \
 && if [ -n "$PKGBUILD_PATH" ]; then pkgbuild="/tmp/PKGBUILDs/$PKGBUILD_PATH"; fi \
 && INSTALL_CHECKDEPENDS="$INSTALL_CHECKDEPENDS" EXTRA_PACKAGES="$EXTRA_PACKAGES" /usr/local/bin/install-pkgbuild-dependencies.sh \
        "$pkgbuild" $ASSUME_INSTALLED \
 && pacman -Scc --noconfirm \
 && rm -rf /tmp/PKGBUILDs /var/cache/pacman/pkg/* /usr/share/man/*