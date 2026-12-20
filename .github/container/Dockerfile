FROM archlinux:base-devel

ARG PKGBUILDS_REPOSITORY=https://github.com/Martchus/PKGBUILDs.git
ARG PKGBUILDS_REF=e9749d38b520aee0ab0c75f191cfdc8ef86b7f7d
ARG PKGBUILD_PATH=
ARG PKGBUILD_CONVERT_TO=
ARG ASSUME_INSTALLED=
ARG EXTRA_PACKAGES=

COPY .github/ci/install-pkgbuild-dependencies.sh /usr/local/bin/install-pkgbuild-dependencies.sh

RUN chmod +x /usr/local/bin/install-pkgbuild-dependencies.sh \
 && printf '\n[ownstuff]\nSigLevel = Optional TrustAll\nServer = https://ftp.f3l.de/~martchus/$repo/os/$arch\n' >> /etc/pacman.conf \
 && pacman -Syu --noconfirm --needed git \
 && git clone --filter=blob:none --no-checkout "$PKGBUILDS_REPOSITORY" /tmp/PKGBUILDs \
 && git -C /tmp/PKGBUILDs fetch --depth 1 origin "$PKGBUILDS_REF" \
 && git -C /tmp/PKGBUILDs checkout --detach FETCH_HEAD \
 && pacman -S --noconfirm --needed perl-file-copy-recursive perl-mojolicious \
 && if [ -n "$PKGBUILD_CONVERT_TO" ]; then \
      package="${PKGBUILD_PATH%%/*}"; \
      from="$(basename "$(dirname "$PKGBUILD_PATH")")"; \
      (cd /tmp/PKGBUILDs && FORCE_VARIANT_CONVERSION=1 perl devel/conv-variant.pl "$from" "$PKGBUILD_CONVERT_TO" "$package"); \
      PKGBUILD_PATH="$package/$PKGBUILD_CONVERT_TO/PKGBUILD"; \
    fi \
 && pkgbuild= \
 && if [ -n "$PKGBUILD_PATH" ]; then pkgbuild="/tmp/PKGBUILDs/$PKGBUILD_PATH"; fi \
 && EXTRA_PACKAGES="$EXTRA_PACKAGES" /usr/local/bin/install-pkgbuild-dependencies.sh \
        "$pkgbuild" $ASSUME_INSTALLED \
 && pacman -Scc --noconfirm \
 && rm -rf /tmp/PKGBUILDs /var/cache/pacman/pkg/* /usr/share/man/*
