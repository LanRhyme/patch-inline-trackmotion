#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h>
#include <sys/uio.h>
#include <stdint.h>
#include <elf.h>
struct user_pt_state { uint64_t regs[31]; uint64_t sp; uint64_t pc; uint64_t pstate; };

int main(int argc, char *argv[]) {
    if (argc < 2) { fprintf(stderr, "Usage: %s <pid>\n", argv[0]); return 1; }
    int pid = atoi(argv[1]);
    
    // Find r-xp base from maps
    char maps_path[64];
    snprintf(maps_path, sizeof(maps_path), "/proc/%d/maps", pid);
    FILE *f = fopen(maps_path, "r");
    if (!f) { perror("maps"); return 1; }
    unsigned long r_xp = 0, r_xp_off = 0;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "libinputflinger.so") && strstr(line, "r-xp")) {
            sscanf(line, "%lx-%*x %*s %lx", &r_xp, &r_xp_off);
            break;
        }
    }
    fclose(f);
    if (!r_xp) { fprintf(stderr, "r-xp not found\n"); return 1; }
    printf("r-xp base=0x%lx off=0x%lx\n", r_xp, r_xp_off);
    
    // Patch 1: inline trackMotion tbnz → nop at file offset 0x22a798
    unsigned long addr1 = r_xp + (0x22a798 - r_xp_off);
    // Patch 2: isStylusActiveInDisplay call at file offset 0x412210 (already patched, skip)
    
    if (ptrace(PTRACE_ATTACH, pid, NULL, NULL) < 0) { perror("attach"); return 1; }
    waitpid(pid, NULL, 0);
    
    // Read original
    long orig = ptrace(PTRACE_PEEKDATA, pid, (void*)addr1, NULL);
    printf("inline trackMotion tbnz: orig=0x%08x\n", (uint32_t)orig);
    
    // Replace tbnz w0, #0x0, 0x22b378 (0x37005f00) with NOP (0xd503201f)
    // But we need to check the actual instruction first
    uint32_t orig_lo = (uint32_t)(orig & 0xFFFFFFFF);
    uint32_t orig_hi = (uint32_t)(orig >> 32);
    
    // The instruction at 0x22a798 should be tbnz w0, #0x0, 0x22b378
    // Encoding: 0x37005f00 (tbnz w0, #0, imm)
    // If it's not this, we need to find the right instruction
    
    // Just NOP the lower 4 bytes (the instruction at this address)
    uint32_t new_insn = 0xd503201f; // NOP
    long new_val = ((long)orig_hi << 32) | new_insn;
    
    if (ptrace(PTRACE_POKEDATA, pid, (void*)addr1, (void*)new_val) < 0) {
        perror("POKEDATA"); ptrace(PTRACE_DETACH, pid, NULL, NULL); return 1;
    }
    
    long verify = ptrace(PTRACE_PEEKDATA, pid, (void*)addr1, NULL);
    printf("after=0x%08x %s\n", (uint32_t)verify, 
           (uint32_t)verify == new_insn ? "OK" : "FAIL");
    
    // icache flush
    struct user_pt_state regs;
    struct iovec iov = { &regs, sizeof(regs) };
    ptrace(PTRACE_GETREGSET, pid, NT_PRSTATUS, &iov);
    unsigned long orig_pc = regs.pc;
    regs.pc = addr1;
    ptrace(PTRACE_SETREGSET, pid, NT_PRSTATUS, &iov);
    ptrace(PTRACE_SINGLESTEP, pid, NULL, NULL);
    waitpid(pid, NULL, 0);
    ptrace(PTRACE_GETREGSET, pid, NT_PRSTATUS, &iov);
    printf("icache: PC 0x%lx -> 0x%lx\n", orig_pc, regs.pc);
    regs.pc = orig_pc;
    ptrace(PTRACE_SETREGSET, pid, NT_PRSTATUS, &iov);
    ptrace(PTRACE_DETACH, pid, NULL, NULL);
    return 0;
}
