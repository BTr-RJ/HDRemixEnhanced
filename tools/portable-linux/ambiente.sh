# Usado pelos .sh deste pacote (nao execute direto). Espera HERE = pasta do pacote.
#   SSF2T_HOME  pasta dos registros, perfil e do caminho lembrado do JSON EOS (padrao: ./online)
DATA="$(realpath -m "${SSF2T_HOME:-$HERE/online}")"

command -v python3 >/dev/null || { echo "Falta o python3 (3.8 ou mais novo)." >&2; exit 1; }

# A biblioteca C++ do pacote (libcxx/) so e usada quando a do sistema e antiga demais (sem GLIBCXX_3.4.32, GCC 13):
# uma do sistema mais nova tem de ganhar, porque os drivers de video podem precisar dela.
SYS_CXX="$( (ldconfig -p || /sbin/ldconfig -p) 2>/dev/null | awk '/libstdc\+\+\.so\.6 .*x86-64/ {print $NF; exit}')" || true
if [ -z "$SYS_CXX" ]; then
  for lib in /usr/lib/x86_64-linux-gnu/libstdc++.so.6 /usr/lib64/libstdc++.so.6 /usr/lib/libstdc++.so.6; do
    [ -e "$lib" ] && SYS_CXX="$lib" && break
  done
fi
if [ -z "$SYS_CXX" ] || ! grep -q GLIBCXX_3.4.32 "$SYS_CXX" 2>/dev/null; then
  export LD_LIBRARY_PATH="$HERE/libcxx${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
