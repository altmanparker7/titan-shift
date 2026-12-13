// List the functions that contain an instruction with a given 64-bit constant operand.
// Usage: -postScript FindConst.java <from> <to> <hexvalue> [hexvalue...]
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import ghidra.program.model.scalar.Scalar;
import java.math.BigInteger;
import java.util.*;

public class FindConst extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Address from = toAddr(args[0]), to = toAddr(args[1]);
        List<Long> wanted = new ArrayList<>();
        for (int i = 2; i < args.length; i++) wanted.add(new BigInteger(args[i], 16).longValue());
        Map<String, List<String>> hits = new TreeMap<>();
        InstructionIterator it = currentProgram.getListing().getInstructions(from, true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            if (ins.getAddress().compareTo(to) >= 0) break;
            for (int op = 0; op < ins.getNumOperands(); op++) {
                for (Object o : ins.getOpObjects(op)) {
                    if (o instanceof Scalar && wanted.contains(((Scalar) o).getValue())) {
                        Function f = getFunctionContaining(ins.getAddress());
                        String name = f == null ? "?" : f.getName() + "@" + f.getEntryPoint();
                        hits.computeIfAbsent(name, k -> new ArrayList<>()).add(ins.getAddress().toString());
                    }
                }
            }
        }
        for (Map.Entry<String, List<String>> e : hits.entrySet())
            println("CONST " + e.getKey() + " " + e.getValue().size() + " first " + e.getValue().get(0));
    }
}
