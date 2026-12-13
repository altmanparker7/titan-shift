// For each binding name, find its registration site and the vtable object created there,
// then report vtable+0x60 (invoke) and vtable+0 (dtor/other).
// Usage: -postScript BindingImpl.java "kids::placeable::level::FollowCamera" ...
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.*;
import java.util.*;

public class BindingImpl extends GhidraScript {
    boolean isText(Address a) {
        MemoryBlock b = currentProgram.getMemory().getBlock(a);
        return b != null && b.isExecute();
    }
    long qword(Address a) throws Exception {
        return currentProgram.getMemory().getLong(a);
    }
    @Override
    public void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        ReferenceManager rm = currentProgram.getReferenceManager();
        for (String needle : getScriptArgs()) {
            println("=== " + needle);
            byte[] nb = needle.getBytes("ISO-8859-1");
            Address a = mem.getMinAddress();
            List<Address> found = new ArrayList<>();
            while (a != null) {
                Address hit = mem.findBytes(a, nb, null, true, monitor);
                if (hit == null) break;
                found.add(hit); a = hit.add(1);
                if (found.size() > 8) break;
            }
            for (Address s : found) {
                println("  string @" + s);
                for (Reference r : rm.getReferencesTo(s)) {
                    Address from = r.getFromAddress();
                    Function f = getFunctionContaining(from);
                    println("   ref @" + from + " in " + (f == null ? "?" : f.getName() + " " + f.getEntryPoint()));
                    if (f == null) continue;
                    // scan the whole function for .rdata objects whose slot0 and slot0x60 are code
                    InstructionIterator it = currentProgram.getListing().getInstructions(f.getBody(), true);
                    int budget = 4000;
                    while (it.hasNext() && budget-- > 0) {
                        Instruction ins = it.next();
                        for (Reference rr : ins.getReferencesFrom()) {
                            Address t = rr.getToAddress();
                            if (t == null) continue;
                            MemoryBlock tb = mem.getBlock(t);
                            if (tb == null || tb.isExecute()) continue;
                            if (!tb.getName().contains("rdata") && !tb.getName().contains("RDATA")) continue;
                            try {
                                Address slot0 = toAddr(Long.toHexString(mem.getLong(t)));
                                Address slot60 = toAddr(Long.toHexString(mem.getLong(t.add(0x60))));
                                if (isText(slot0) && isText(slot60) && slot60.getOffset() != slot0.getOffset()) {
                                    println("      VTABLE " + t + "  slot0=" + slot0 + "  slot+0x60=" + slot60
                                            + "  (near insn " + ins.getAddress() + ")");
                                }
                            } catch (Exception e) { }
                        }
                    }
                }
            }
            println("=== END " + needle);
        }
    }
}
