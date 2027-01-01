// Puente para correr el sistema de Windows dentro de Nexus.
// Android no deja ejecutar directamente un programa bajado, pero sí cargarlo desde uno que vino en la APK.
// Cada vez que Box64 o Wine lanzan un programa ARM de la carpeta rootfs, se pasa por el cargador incluido (libcargador.so).
#define _GNU_SOURCE
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static char cargador[512], yo[512], raiz[512];

__attribute__((constructor)) static void empezar(void) {
    const char *c = getenv("NEXUS_CARGADOR"), *p = getenv("NEXUS_PUENTE"), *r = getenv("NEXUS_RAIZ");
    if (c) strncpy(cargador, c, sizeof cargador - 1);
    if (p) strncpy(yo, p, sizeof yo - 1);
    if (r) strncpy(raiz, r, sizeof raiz - 1);
}

static int es_arm(const char *ruta) {
    char real[4096];
    if (!*cargador || !*raiz || !realpath(ruta, real) || strncmp(real, raiz, strlen(raiz))) return 0;
    int f = open(real, O_RDONLY | O_CLOEXEC); if (f < 0) return 0;
    Elf64_Ehdr h; ssize_t n = read(f, &h, sizeof h); close(f);
    return n == sizeof h && !memcmp(h.e_ident, ELFMAG, SELFMAG) && h.e_machine == EM_AARCH64;
}

// Arma los argumentos para pasar el programa por el cargador. a debe tener lugar para n + 8.
static void envolver(char **a, const char *ruta, char *const argv[], int n) {
    int k = 0;
    a[k++] = cargador; a[k++] = "--argv0"; a[k++] = n ? argv[0] : (char *) ruta;
    if (*yo) { a[k++] = "--preload"; a[k++] = yo; }
    a[k++] = (char *) ruta;
    for (int i = 1; i < n; i++) a[k++] = argv[i];
    a[k] = NULL;
}
static int cuantos(char *const argv[]) { int n = 0; while (argv && argv[n]) n++; return n; }

static int lanzar(const char *ruta, char *const argv[], char *const envp[]) {
    if (!es_arm(ruta)) return syscall(SYS_execve, ruta, argv, envp);
    int n = cuantos(argv); char *a[n + 8]; envolver(a, ruta, argv, n);
    return syscall(SYS_execve, cargador, a, envp);
}

static int buscar(const char *archivo, char *const argv[], char *const envp[]) {
    if (strchr(archivo, '/')) return lanzar(archivo, argv, envp);
    const char *p = getenv("PATH"); char r[4096]; int error = ENOENT;
    while (p && *p) {
        const char *f = strchrnul(p, ':');
        if ((size_t) (f - p) + strlen(archivo) + 2 < sizeof r) {
            memcpy(r, p, f - p); r[f - p] = '/'; strcpy(r + (f - p) + 1, archivo);
            if (!access(r, F_OK)) { lanzar(r, argv, envp); if (errno != ENOENT) error = errno; }
        }
        p = *f ? f + 1 : f;
    }
    errno = error; return -1;
}

int execve(const char *r, char *const a[], char *const e[]) { return lanzar(r, a, e); }
int execv(const char *r, char *const a[]) { return lanzar(r, a, environ); }
int execvp(const char *r, char *const a[]) { return buscar(r, a, environ); }
int execvpe(const char *r, char *const a[], char *const e[]) { return buscar(r, a, e); }

typedef int (*spawn_t)(pid_t *, const char *, const posix_spawn_file_actions_t *, const posix_spawnattr_t *, char *const[], char *const[]);
static int engendrar(const char *nombre, pid_t *p, const char *r, const posix_spawn_file_actions_t *f, const posix_spawnattr_t *t, char *const v[], char *const e[]) {
    spawn_t real = (spawn_t) dlsym(RTLD_NEXT, nombre);
    if (!es_arm(r)) return real(p, r, f, t, v, e);
    int n = cuantos(v); char *a[n + 8]; envolver(a, r, v, n);
    return real(p, cargador, f, t, a, e);
}
int posix_spawn(pid_t *p, const char *r, const posix_spawn_file_actions_t *f, const posix_spawnattr_t *t, char *const v[], char *const e[]) { return engendrar("posix_spawn", p, r, f, t, v, e); }
int posix_spawnp(pid_t *p, const char *r, const posix_spawn_file_actions_t *f, const posix_spawnattr_t *t, char *const v[], char *const e[]) {
    if (!strchr(r, '/')) {
        const char *c = getenv("PATH"); char s[4096];
        while (c && *c) {
            const char *h = strchrnul(c, ':');
            if ((size_t) (h - c) + strlen(r) + 2 < sizeof s) { memcpy(s, c, h - c); s[h - c] = '/'; strcpy(s + (h - c) + 1, r); if (es_arm(s)) return engendrar("posix_spawn", p, s, f, t, v, e); }
            c = *h ? h + 1 : h;
        }
    }
    return engendrar("posix_spawnp", p, r, f, t, v, e);
}

// Android no deja volver ejecutable un archivo que ya se modificó en memoria (execmod) ni nada de la tarjeta.
// Box64 traduce el código de Windows y nunca lo ejecuta directamente: le basta con poder leerlo.
#ifdef SIMULAR // solo en pruebas: niega lo mismo que SELinux en un celular, con archivos de Windows
#include <stdio.h>
static int pedir(void *d, size_t n, int p) {
    if (p & PROT_EXEC) {
        FILE *f = fopen("/proc/self/maps", "re"); char l[1024]; unsigned long a, b;
        while (f && fgets(l, sizeof l, f)) if (sscanf(l, "%lx-%lx", &a, &b) == 2 && a < (unsigned long) d + n && b > (unsigned long) d && (strstr(l, "-windows/") || strstr(l, "drive_c"))) { fclose(f); errno = EACCES; return -1; }
        if (f) fclose(f);
    }
    return syscall(SYS_mprotect, d, n, p);
}
#else
#define pedir(d, n, p) syscall(SYS_mprotect, d, n, p)
#endif
int mprotect(void *d, size_t n, int p) {
    int r = pedir(d, n, p);
#ifndef SIN_ARREGLO
    if (r && (p & PROT_EXEC) && (errno == EACCES || errno == EPERM)) r = syscall(SYS_mprotect, d, n, (p & ~PROT_EXEC) | PROT_READ);
#endif
    return r;
}
void *mmap(void *d, size_t n, int p, int m, int f, off_t o) {
    void *r = (void *) syscall(SYS_mmap, d, n, p, m, f, o);
    if (r == MAP_FAILED && (p & PROT_EXEC) && f >= 0 && (errno == EACCES || errno == EPERM)) r = (void *) syscall(SYS_mmap, d, n, (p & ~PROT_EXEC) | PROT_READ, m, f, o);
    return r;
}
void *mmap64(void *d, size_t n, int p, int m, int f, off_t o) { return mmap(d, n, p, m, f, o); }
